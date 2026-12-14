---
title: "Working with Files: Text and Binary I/O"
slug: "files-as-databases-writing-and-reading-files"
date: "2023-12-24T10:36:02.834Z"
updated: "2026-12-13"
description: "How a C program opens, reads, writes and closes files through FILE streams: characters, lines, formatted text, binary records, random access and safe replacement, ending with a command-line Caesar cipher."
tags: [c-programming, file-handling, fopen, fread, fwrite, fseek, binary-files, csv, caesar-cipher]
series: "c-programming"
series_order: 34
teaches: [fopen-modes, text-vs-binary-mode, fgetc-fputc, int-for-eof, fgets-fputs, fprintf-fscanf, fread-fwrite, feof-vs-ferror, fseek-ftell-rewind, update-modes-and-append, record-files, temp-file-and-rename, csv-parsing, caesar-cipher-project]
mentions: [file-streams-vs-descriptors, stdio-buffering-modes, fflush, perror, errno, argc-argv, strtol, sscanf, struct-padding-alignment, endianness, realloc-temp-pattern, ctype-functions, tmpfile, exit-status]
prerequisites: [basic-inputoutput-channels, inputouput-in-c, strings-in-c-are-special, you-need-structures, dynamic-memory-in-c]
merged_from: [files-as-databases-writing-and-reading-files, cat-in-c, basic-file-handling-programming-questions, bigger-example-2-simple-text-file-encryption-and-decryption]
---

Everything a program keeps in variables disappears when it exits, while a file outlives it, so files hold a program's results, its configuration and small databases of records. `stdin`, `stdout` and `stderr` are values of type `FILE *`, as [Talking to the Terminal](/basic-inputoutput-channels#standard-streams) showed, and [Standard Streams, Buffering, and File Descriptors](/inputouput-in-c#stdio-buffer) explained the buffer and file descriptor behind each. This chapter opens streams on named files and reads and writes them by character, by line, as formatted text and as fixed-size binary records a program can jump between. It uses [Strings](/strings-in-c-are-special) for `fgets`, [Structures](/you-need-structures) for records and [Dynamic Memory](/dynamic-memory-in-c) in the practice problems.

## Opening and closing a file {#fopen}

`fopen(path, mode)` opens the file named `path` and returns a `FILE *` for it, or `NULL` if the file cannot be opened, for example because it does not exist or the program lacks permission. Every call must be checked. On POSIX systems `fopen` also stores a reason code in `errno`, and `perror(s)` prints `s`, a colon and a description of the reason on `stderr`, for example `nosuch.txt: No such file or directory`.

The mode says what the program will do and what happens to an existing file:

| Mode | Reads | Writes | If the file exists | If it does not exist |
|---|---|---|---|---|
| `"r"` | yes | no | read from the start | `fopen` fails |
| `"w"` | no | yes | emptied to length 0 | created |
| `"a"` | no | yes, always at the end | kept | created |
| `"r+"` | yes | yes | kept, position at the start | `fopen` fails |
| `"w+"` | yes | yes | emptied to length 0 | created |
| `"a+"` | yes | yes, always at the end | kept | created |

A `b` in the mode (`"rb"`, `"wb"`, `"r+b"` or equivalently `"rb+"`) opens the file in binary mode, which the section on [text and binary mode](#text-vs-binary) explains. Since C11 an `x` after `w` (`"wx"`, `"w+x"`, `"wbx"`) makes `fopen` fail if the file already exists, which protects a file from being overwritten by accident.

`fclose(f)` writes out the stream's buffer, releases the stream and returns 0, or `EOF` on failure. A full disk is often reported only when the buffer is written out, possibly inside `fclose` ([fflush and what it promises](/inputouput-in-c#fflush)), so a program writing important data checks that result too. Using the `FILE *` after `fclose`, including closing it again, is undefined behaviour. When `main` returns or the program calls `exit`, the library flushes and closes every open stream, but a program that opens files in a loop must close them as it goes, because open streams are a limited resource.

> [!DEEPER] Going deeper: what the C standard promises about fopen
> - The C standard guarantees only `FOPEN_MAX` streams open at once (at least 8); a Linux process typically gets about a thousand file descriptors.
> - The C standard does not require `fopen` to set `errno`; POSIX does, which is why `perror` gives a useful message on Linux and macOS. Portable code tests for `NULL` and treats the message as extra information.
> - A file open in two streams has two buffers, so one may not see the other's writes until they are flushed.
> - A mode string that does not start with `r`, `w` or `a` is undefined behaviour; glibc returns `NULL` with `errno` set to `EINVAL`.

> [!SEE] Practice in See
> - [Files: fopen, fprintf, fgets](see:lesson/files) writes a file and reads it back line by line.
> - [When fopen fails](see:example/files/open-errors-perror) reports each failure with `perror`.

<Quiz id="q1" />

## Copying a file one character at a time {#fgetc-fputc}

The Unix command `cat` writes the files named on its command line to standard output, one after another. A small version needs the two simplest file functions. `fgetc(f)` reads the next byte from `f` and returns it as an `unsigned char` converted to `int`, so a value from 0 to 255, or the negative constant `EOF` when nothing is left or a read error occurs. `fputc(ch, f)` writes one byte and returns it, or `EOF` on failure. The file names arrive in `argv[1]` to `argv[argc - 1]`, as [Anatomy of a C Program](/structure-of-a-c-program#argc-argv) explained.

```c title="mycat.c"
#include <stdio.h>
#include <stdlib.h>

static int copy(FILE *in, FILE *out) {
    int ch;                      /* int, so that EOF fits */
    while ((ch = fgetc(in)) != EOF)
        if (fputc(ch, out) == EOF)
            return -1;
    return ferror(in) ? -1 : 0;
}

int main(int argc, char *argv[]) {
    int status = EXIT_SUCCESS;
    for (int i = 1; i < argc; i++) {
        FILE *in = fopen(argv[i], "r");
        if (in == NULL) {
            perror(argv[i]);
            status = EXIT_FAILURE;
            continue;
        }
        if (copy(in, stdout) != 0)
            status = EXIT_FAILURE;
        fclose(in);
    }
    return status;
}
```

With `a.txt` holding the line `first file` and `b.txt` holding `second file`, the command `./mycat a.txt nosuch.txt b.txt` prints both lines on standard output and `nosuch.txt: No such file or directory` on standard error, and exits with status 1: a missing file does not stop the other copies, and the status still tells a script that something failed. The `ferror` call after the loop asks whether the loop ended on a read error rather than the end of the file; the section on [feof and ferror](#feof-ferror) explains why both return `EOF`.

### Why the character variable must be an int {#int-for-eof}

`fgetc` has 257 different results to report: the 256 possible byte values and `EOF`. A `char` has only 256 values, so storing the result in a `char` merges two of them. The program below writes the bytes `'A'`, 255 and `'B'` and reads them back twice, into a `char` and into an `int`; the `n < 10` limit stops the faulty loop from running forever.

```c title="eofchar.c"
#include <stdio.h>

int main(void) {
    FILE *f = fopen("bytes.bin", "wb");
    if (f == NULL) return 1;
    fputc('A', f); fputc(0xFF, f); fputc('B', f);
    fclose(f);

    f = fopen("bytes.bin", "rb");
    if (f == NULL) return 1;
    char c;                      /* the bug */
    int n = 0;
    while ((c = fgetc(f)) != EOF && n < 10)
        n++;
    printf("char loop: %d bytes\n", n);

    rewind(f);
    int ch;                      /* the fix */
    n = 0;
    while ((ch = fgetc(f)) != EOF)
        n++;
    printf("int loop:  %d bytes\n", n);
    fclose(f);
    return 0;
}
```

<SeeLink src="verify/see/eofchar.c" label="Step through this in See" />

Whether plain `char` is signed is up to the implementation, as [Data Types](/types-in-c#char-signedness) explained. On x86-64 Linux it is signed, and the program prints `char loop: 1 bytes` and then `int loop:  3 bytes`. Built with gcc's `-funsigned-char`, which makes plain `char` unsigned as on ARM Linux, the same source prints `char loop: 10 bytes`, and gcc's `-Wextra` warns that the comparison `c != EOF` "is always true due to limited range of data type".

**Interview question.** A loop reads a file with `char c; while ((c = fgetc(f)) != EOF)`. What goes wrong when `char` is signed, and what goes wrong when it is unsigned?

> [!SOLUTION] Show solution
> 1. `fgetc` returns the byte 255 as the `int` 255 and the end of the file as `EOF`, which is -1 with glibc. These are different `int` values.
> 2. With a signed 8-bit `char`, storing 255 gives -1 (the conversion of an out-of-range value is implementation-defined, and every common compiler wraps it). Then `c` is converted back to `int` for the comparison:
>
>    $$
>    \begin{aligned}
>    (\text{char})255 &= -1\\
>    -1 &= \texttt{EOF}
>    \end{aligned}
>    $$
>
>    so the comparison is true and the loop stops early at the first byte 255, which can occur in any binary file and in text encoded as Latin-1 (where it is the letter ÿ).
> 3. With an unsigned `char`, `c` holds only 0 to 255, and storing `EOF` gives 255. Since $255 \ne -1$, the test `c != EOF` is true for every value `c` can hold, so the loop does not end, and a copy loop keeps writing the byte 255.
> 4. Declaring the variable `int` keeps all 257 results apart. The same rule holds for `getchar` and `getc`.

<Quiz id="q2" />

### Copying in blocks {#block-copy}

`fgetc` and `fputc` make one function call per byte. `fread(buf, 1, sizeof buf, in)` copies up to `sizeof buf` bytes into the array `buf` in one call and returns how many it copied, which is 0 at the end of the file. `fwrite(buf, 1, n, out)` writes `n` bytes and returns how many it wrote, fewer only on an error. A block copy loops on `n = fread(buf, 1, sizeof buf, in)`, writing `n` bytes each time, while `n` is greater than 0.

<details><summary>Full program</summary>

```c title="copy_block.c"
#include <stdio.h>
#include <stdlib.h>

int main(int argc, char *argv[]) {
    if (argc != 3) {
        fprintf(stderr, "usage: %s FROM TO\n", argv[0]);
        return EXIT_FAILURE;
    }
    FILE *in = fopen(argv[1], "rb");
    if (in == NULL) { perror(argv[1]); return EXIT_FAILURE; }
    FILE *out = fopen(argv[2], "wb");
    if (out == NULL) {
        perror(argv[2]); fclose(in); return EXIT_FAILURE;
    }
    char buf[4096];
    size_t n;
    int failed = 0;
    while ((n = fread(buf, 1, sizeof buf, in)) > 0)
        if (fwrite(buf, 1, n, out) != n) { failed = 1; break; }
    if (ferror(in))
        failed = 1;
    fclose(in);
    if (fclose(out) != 0)
        failed = 1;
    if (failed) perror("copy");
    return failed ? EXIT_FAILURE : EXIT_SUCCESS;
}
```

</details>

Both programs make the same system calls, because `fgetc` already fetches a whole buffer from the operating system and hands it out from memory, and `fputc` collects bytes until its buffer is full. What the block copy saves is library calls. [System calls](/system-calls#counting-calls) counts the same `read` and `write` calls for a copy program that calls them directly.

> [!REALRUN] On a real machine
> Both programs copied a 64 MiB file (67,108,864 random bytes) on an x86-64 Linux machine, compiled by gcc with optimisation. `copy_char` is the `fgetc`/`fputc` loop and `copy_block` the program above. Three runs each took:
>
> ```text
> copy_char   real 0.119 s   0.120 s   0.127 s
> copy_block  real 0.020 s   0.031 s   0.028 s
> ```
>
> Counting system calls with `strace -c` gave the same numbers for both programs:
>
> ```text
> calls  syscall
> 16384  write
> 16386  read
> ```
>
> Each `read` and `write` moved 4096 bytes, the buffer size glibc chose, and $16384 \times 4096 = 67108864$. The two extra reads are the final one that returns 0 and one made while loading the C library. The block copy was about four times faster because it makes about 16 thousand library calls in each direction instead of 67 million.

> [!DEEPER] Going deeper: why fgetc costs more than a memory read
> - The C standard requires the stream functions to be safe to call from several threads, so each stream carries a lock, and every `fgetc` is a full library call that checks the lock and the buffer before handing out one byte. POSIX offers `getc_unlocked` for single-threaded loops, and `setvbuf`, covered in [Standard Streams, Buffering, and File Descriptors](/inputouput-in-c#setvbuf), changes the buffer size.
> - `getc` and `putc` do the same jobs as `fgetc` and `fputc`, but they may be macros that evaluate the stream argument more than once, so pass them a plain variable rather than an expression such as `files[i++]`.

## Text mode and binary mode {#text-vs-binary}

Unix-like systems end each line with the single byte LF (`'\n'`, 0x0a). Windows traditionally ends each line with the two bytes CR LF (0x0d 0x0a).

C hides this difference behind two kinds of stream. A text stream is a sequence of lines, each ending in `'\n'`, and the library may translate between that and whatever the system stores. A binary stream is a sequence of bytes read back exactly as written. On Linux and macOS the two are identical, so the `b` in a mode changes nothing. On Windows, a text-mode stream turns each `'\n'` into CR LF on output and CR LF back into `'\n'` on input.

![Byte boxes for hi and a newline: 68 69 0a on Linux, 68 69 0d 0a on Windows text mode, 68 69 0a on Windows binary mode, and h i \r \n when that Windows file is read on Linux](figures/text-binary.svg)

*Figure 1. The same three characters reach the file differently in text mode on Windows, and the extra CR reappears when that file is read on Linux.*

A program that handles non-text data, such as images, archives or the binary records later in this chapter, must therefore use binary mode, so that no byte is translated on any system.

> [!DEEPER] Going deeper: what text mode allows the library to change
> - On Linux, a file written in Windows text mode shows `'\r'` before every `'\n'`: `fgets` returns `"hi\r\n"`, so a careful line reader strips a trailing `'\r'` as well as the newline.
> - Windows text mode also treats the byte 0x1a (Ctrl-Z) as the end of the file when reading.
> - The C standard promises that text read back equals text written only if the data consists of printing characters, tabs and newlines, no line ends in a space just before its newline, and the last character is a newline. Outside those conditions the implementation may drop trailing spaces or a final unterminated line. For text streams `ftell` returns an unspecified value that only `fseek` with `SEEK_SET` can use, because a count of characters read does not match a byte offset when two bytes become one character.

<Quiz id="q3" />

## Reading lines: fgets and fputs {#fgets-fputs}

Most text files are processed a line at a time. `fgets(buf, n, f)` reads characters into `buf` until it has stored a newline, has stored `n - 1` characters or has reached the end of the file, and then adds `'\0'`. It returns `buf`, or `NULL` if the file had ended before it stored anything or a read error occurred. The newline, when there is one, stays in the buffer, as [Strings](/strings-in-c-are-special#fgets) showed for `stdin`. `fputs(s, f)` writes the string `s` without adding a newline, unlike `puts`, which writes to `stdout` and adds one.

A line longer than the buffer arrives in pieces. With a 16-byte buffer, a 43-character line comes back as a 15-character piece, another 15-character piece and a final piece that ends in `'\n'`, so a program that numbers lines counts a new line only after a piece that ended with `'\n'`. The program below numbers the lines of `poem.txt`, whose second line is 43 characters long and whose last line has no newline at all.

```c title="numlines.c"
#include <stdio.h>
#include <string.h>

int main(void) {
    FILE *in = fopen("poem.txt", "r");
    if (in == NULL) { perror("poem.txt"); return 1; }
    char buf[16];
    int lineno = 1, at_start = 1;
    while (fgets(buf, sizeof buf, in) != NULL) {
        if (at_start)
            printf("%3d: ", lineno);
        fputs(buf, stdout);
        at_start = strchr(buf, '\n') != NULL;
        if (at_start)
            lineno++;
    }
    if (ferror(in))
        perror("poem.txt");
    else if (!at_start)          /* last line had no '\n' */
        putchar('\n');
    fclose(in);
    return 0;
}
```

The output is three numbered lines:

```text output-of="numlines.c"
  1: Roses are red,
  2: this line is much longer than sixteen bytes
  3: end
```

<SeeLink src="verify/see/numlines.c" label="Step through this in See" />

Printing a number before every `fgets` call would number the three pieces of the long line separately, and a larger buffer makes long lines rarer without removing them.

### End of file versus a read error {#feof-ferror}

Every reading function returns the same signal, `EOF` or `NULL`, when the file has ended and when a read error occurred. The stream records which happened in two flags: `feof(f)` is true once a read has tried to go past the end of the file, and `ferror(f)` once a read or write has failed. The correct pattern loops on the return value of the reading function and asks `feof` or `ferror` only after the loop, as `numlines.c` does.

`feof` does not look ahead. After `fgets` has read a last line that ends in `'\n'`, the flag is still clear, because `fgets` stopped at the newline and never tried to read past the end. A loop that tests `feof` before it reads therefore runs once more:

```c id="feof-loop"
    while (!feof(in)) {          /* wrong loop test */
        fgets(line, sizeof line, in);
        fputs(line, stdout);
    }
```

That extra `fgets` call finds nothing, returns `NULL` and leaves `line` unchanged, so the last line is printed twice: on a file whose two lines `alpha` and `beta` each end in a newline, the loop prints `alpha`, `beta`, `beta`. If the last line has no newline, `fgets` meets the end while reading it and sets the flag, so the wrong loop happens to work on such a file, which is why the bug survives casual testing. On an empty file the first `fgets` already fails, and `fputs` is handed the uninitialised array, which is undefined behaviour.

Both flags are sticky: they stay set until `clearerr(f)` or `rewind(f)` clears them, and a successful `fseek` clears the end-of-file flag. A program that reads to the end and later reads again, for example after another program has appended to the file, must clear the flag first.

> [!SEE] Practice in See
> - [Write a file, read it back line by line](see:example/files/write-then-read-lines) writes lines and reads them back with `fgets`.
> - [The while (!feof) bug, explained](see:example/files/feof-loop-bug) prints the last line twice, then fixes it.

<Quiz id="q4" />

## Formatted text: fprintf, fscanf and CSV files {#fprintf-fscanf}

`fprintf(f, format, ...)` works like `printf` but writes to the stream `f`, and returns the number of characters written or a negative value on error; `fprintf(stderr, ...)` reports a problem without mixing it into the normal output. `fscanf(f, format, ...)` is `scanf` reading from `f`: it returns the number of items it assigned, or `EOF` if the input ended before the first conversion, as [Talking to the Terminal](/basic-inputoutput-channels#scanf-return) described.

### Parsing a CSV line {#csv}

A comma-separated values (CSV) file stores a table as text, one row per line with the fields separated by commas. Reading it with `fscanf` alone is fragile: on a line that does not match the format, `fscanf` stops mid-line and the next call starts at the same unconsumed characters. A loop that continues while `fscanf(f, "%d,%49[^,],%f\n", ...)` returns 3 therefore stops at the first bad line, so a header such as `id,name,salary` makes it read no records at all, and a bad line in the middle silently drops every line after it. A sturdier reader takes each line with `fgets` and parses it with `sscanf`, which works like `fscanf` on a string; a bad line is reported and skipped, and the next `fgets` starts cleanly at the following line.

<details><summary>Full program</summary>

```c title="csv.c"
#include <stdio.h>

int main(void) {
    FILE *in = fopen("staff.csv", "r");
    if (in == NULL) { perror("staff.csv"); return 1; }
    char line[128], name[32];
    int id, lineno = 0, bad = 0;
    double salary, total = 0;
    while (fgets(line, sizeof line, in) != NULL) {
        lineno++;
        if (sscanf(line, "%d,%31[^,],%lf",
                   &id, name, &salary) != 3) {
            fprintf(stderr, "line %d skipped\n", lineno);
            bad++;
            continue;
        }
        printf("%4d %-8s %9.2f\n", id, name, salary);
        total += salary;
    }
    fclose(in);
    printf("total %.2f, %d bad\n", total, bad);
    return 0;
}
```

</details>

The conversion `%31[^,]` reads up to 31 characters that are not commas, so a name may contain spaces, and the width leaves room for the terminator in the 32-byte array. The file `staff.csv` has five lines: the header `id,name,salary`, then `101,Asha,52000.50`, `102,Ben,48000`, a broken line `oops`, and `103,Chen Li,61000`. The program prints the three good rows and the line `total 161000.50, 2 bad`, and it reports `line 1 skipped` and `line 4 skipped` on standard error.

This parser handles simple files only: real CSV allows a quoted field to contain commas, quotes and newlines, and `%d` has undefined behaviour if the number does not fit in an `int`. Robust code uses `strtol` and `strtod`, which report overflow, as [Defensive C](/secure-coding-in-c#input-validation) shows.

## Binary records with fread and fwrite {#fread-fwrite}

A text file stores every number as digits that must be parsed again when read. A program that stores data only for itself can write the bytes of its variables directly, and a file of fixed-size binary records then works as a small database: record $k$ starts at byte $k$ times the record size, so the program can go straight to it.

`fwrite(ptr, size, count, f)` writes `count` elements of `size` bytes each, starting at `ptr`, and `fread(ptr, size, count, f)` reads up to `count` elements. Both return, as a `size_t`, the number of complete elements transferred. A value smaller than `count` means that the file ended or an error occurred, and `feof` and `ferror` tell the two apart.

```c title="students.c"
#include <stdio.h>

struct student { char name[30]; int roll; float marks; };

int main(void) {
    struct student out[3] = {
        {"Asha", 101, 88.5f}, {"Ben", 102, 72.0f},
        {"Chen", 103, 91.25f}
    };
    FILE *f = fopen("students.bin", "wb");
    if (f == NULL) { perror("students.bin"); return 1; }
    size_t n = fwrite(out, sizeof out[0], 3, f);
    if (fclose(f) != 0 || n != 3) { perror("write"); return 1; }

    f = fopen("students.bin", "rb");
    if (f == NULL) { perror("students.bin"); return 1; }
    struct student s;
    while (fread(&s, sizeof s, 1, f) == 1)
        printf("%-5s %d %5.2f\n", s.name, s.roll, s.marks);
    if (ferror(f)) perror("read");
    printf("%zu bytes per record, end at %ld\n",
           sizeof s, ftell(f));
    fclose(f);
    return 0;
}
```

<SeeLink src="verify/see/students.c" label="Step through this in See" />

The program prints the three students, `Asha 101 88.50`, `Ben 102 72.00` and `Chen 103 91.25`, and then `40 bytes per record, end at 120`. The reading loop needs no record count: it stops when `fread` returns 0. The name takes 30 bytes and the `int` must start at a multiple of 4, so the compiler inserts 2 bytes of padding after the name, as [Structures](/you-need-structures#padding-alignment) explained:

$$
\begin{aligned}
30 + 2 + 4 + 4 &= 40 \text{ bytes per record}\\
3 \times 40 &= 120 \text{ bytes in the file}
\end{aligned}
$$

![students.bin as three 40-byte records at offsets 0, 40 and 80, with record 1 expanded into name bytes 0 to 29, padding 30 and 31, roll 32 to 35 and marks 36 to 39](figures/record-file.svg)

*Figure 2. A file of fixed-size records: record k starts at byte 40k, and each record copies the structure's memory layout, padding included.*

> [!REALRUN] On a real machine
> The first 48 bytes of `students.bin`, written by gcc's build of `students.c` on x86-64 Linux and dumped with `od -A d -t x1` (offsets in decimal, bytes in hexadecimal):
>
> ```text output-of="students_od"
> 0000000 41 73 68 61 00 00 00 00 00 00 00 00 00 00 00 00
> 0000016 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00
> 0000032 65 00 00 00 00 00 b1 42 42 65 6e 00 00 00 00 00
> ```
>
> Bytes 0 to 3 are `Asha` in ASCII, and the rest of the name array is zero because a partly initialised array is filled with zeros. The roll number 101 is 0x65 and appears at byte 32 as `65 00 00 00`, least significant byte first, because x86-64 is little-endian. The `float` 88.5 is 0x42b10000 and appears at byte 36 as `00 00 b1 42`. Record 1 begins at byte 40 with `42 65 6e`, which is `Ben`. The two padding bytes 30 and 31 happened to be zero in this run; the C standard leaves their values unspecified.

Writing a structure's bytes is fast and simple, but only programs with the same memory layout can read the file: another compiler or machine may use a different `int` size, padding, byte order or floating-point format, and padding bytes can carry leftover memory contents into the file. A pointer member cannot be written this way at all, because `fwrite` stores the address, which means nothing to the next run, and none of the data it points to. Variable-length data, such as a heap array of subjects, is written as a count followed by that many elements; the reader reads the count, allocates the array and reads the elements. [Practice problem 6](#practice) builds a portable format.

<Quiz id="q5" />

## Random access: fseek, ftell and rewind {#fseek-ftell}

Reading record 900 of a 1000-record file should not require reading the 900 records before it. Every stream has a file position indicator, the offset of the byte the next read or write will use. Each read or write advances it, and three functions inspect or move it.

![The 11 bytes of two.txt at offsets 0 to 10, with SEEK_SET at 0, the current position at 6 and SEEK_END at 11](figures/file-position.svg)

*Figure 3. The file position indicator after fgets has read the first line of two.txt: the next byte read is the b at offset 6.*

- `fseek(f, offset, whence)` moves the position to `offset` bytes from a starting point: the beginning of the file for `SEEK_SET`, the current position for `SEEK_CUR`, or the end of the file for `SEEK_END`. The offset has type `long` and may be negative. `fseek` returns 0 on success and a nonzero value on failure, for example on a pipe or a terminal, which cannot seek.
- `ftell(f)` returns the current position as a `long`, or `-1L` on failure.
- `rewind(f)` moves to the start of the file and also clears the error and end-of-file flags. It behaves like `(void)fseek(f, 0L, SEEK_SET)` followed by `clearerr(f)`.

With 40-byte records, record $k$ starts at offset $40k$, so `fseek(f, k * 40L, SEEK_SET)` reaches it. The program below opens `students.bin` with `"r+b"`, which allows reading and writing without emptying the file, reads record 1, adds 5 to the marks and writes it back in place.

```c title="update.c"
#include <stdio.h>

struct student { char name[30]; int roll; float marks; };

int main(void) {
    FILE *f = fopen("students.bin", "r+b");
    if (f == NULL) { perror("students.bin"); return 1; }
    struct student s;
    long k = 1;                          /* the second record */
    if (fseek(f, k * (long)sizeof s, SEEK_SET) != 0 ||
        fread(&s, sizeof s, 1, f) != 1) { fclose(f); return 1; }
    s.marks += 5;
    fseek(f, -(long)sizeof s, SEEK_CUR); /* back to its start */
    fwrite(&s, sizeof s, 1, f);
    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    printf("%ld bytes, %ld records\n", size, size / (long)sizeof s);
    rewind(f);
    while (fread(&s, sizeof s, 1, f) == 1)
        printf("%-5s %d %5.2f\n", s.name, s.roll, s.marks);
    return fclose(f) != 0;
}
```


<SeeLink src="verify/see/update.c" label="Step through this in See" />

The first run prints `120 bytes, 3 records` and shows Ben with 77.00; a second run raises him to 82.00, and the file stays at 120 bytes because the record was overwritten. Two details matter.

1. After `fread` the position is 80, the end of record 1, so the program moves back 40 bytes before writing, with the offset written as `-(long)sizeof s`.
2. An update stream must not switch directly between reading and writing, because its one buffer serves one direction at a time. The C standard requires `fseek`, `fsetpos` or `rewind` between a read and a following write (unless the read hit the end of the file), and `fflush` or a positioning call between a write and a following read; otherwise the behaviour is undefined. The two `fseek` calls after `fread` and after `fwrite` satisfy these rules.

> [!DEEPER] Going deeper: file sizes, large files and fgetpos
> - The cast in `-(long)sizeof s` matters: `sizeof` gives an unsigned `size_t`, so `-sizeof s` is the huge value $2^{64} - 40$ on a 64-bit system, and it becomes -40 as a `long` only through implementation-defined conversion.
> - `fseek(f, 0, SEEK_END)` then `ftell(f)` is a common way to find a file's size and works for binary streams on Linux, macOS and Windows, but the C standard says a binary stream "need not meaningfully support" `SEEK_END`. POSIX `stat` reports the size directly.
> - `ftell` returns a `long`, which is 32 bits on 64-bit Windows, so positions beyond 2 GiB do not fit. POSIX has `fseeko` and `ftello` with the 64-bit `off_t`.
> - `fgetpos` and `fsetpos` save and restore a position in an `fpos_t`, which can also hold the state of a multibyte text stream.

> [!SEE] Practice in See
> - [Saving structs with fwrite and fread](see:example/files/binary-records) writes structs with one `fwrite` and reads them back.
> - [Updating one record in place](see:example/files/update-record-in-place) seeks to one record and changes it.
> - [A hex dump of a binary file](see:example/files/hexdump) shows padding and byte order in the file.

<Quiz id="q6" />

## Append mode and the update modes {#append-update}

Append mode exists for files that only grow, such as logs: in modes `"a"` and `"a+"`, every write goes to the end of the file, whatever the position was before. In `"a+"` mode `fseek` still moves the position for reads, so a program can read any record, but it cannot overwrite one. Opening `students.bin` with `"a+b"`, reading record 0, setting its marks to 0, seeking back to offset 0 and calling `fwrite` leaves record 0 unchanged: the file grows from 120 to 160 bytes, with the changed `Asha 101 0.00` as a fourth record.

> [!DEEPER] Going deeper: appending to a shared log
> On POSIX systems the operating system itself moves each append-mode write to the end of the file, so two programs appending to the same log do not overwrite each other's lines.

The usual choices are:

| Task | Mode |
|---|---|
| Read a file that must exist | `"r"` or `"rb"` |
| Create a new file, or replace an old one completely | `"w"` or `"wb"` |
| Add lines at the end and leave the rest alone | `"a"` |
| Read and change records in place | `"r+b"` (create the file first with `"wb"` if it is missing) |
| Create a new file to write and then read back | `"w+b"` |

Because `"w"` empties the file as soon as `fopen` succeeds, `./caesar e 3 notes.txt notes.txt` destroys its input before reading it.

<Quiz id="q7" />

## Deleting a record: a temporary file and rename {#temp-and-rename}

C cannot remove bytes from the middle of a file. To delete a line or a record, a program writes a new file containing everything it keeps and puts it in place of the old one, in an order that decides what survives a crash.

<details><summary>Full program</summary>

```c title="delline.c"
#include <stdio.h>

int main(void) {
    const char *path = "todo.txt", *tmp = "todo.txt.tmp";
    int target = 2, lineno = 1, ch;
    FILE *in = fopen(path, "r");
    if (in == NULL) { perror(path); return 1; }
    FILE *out = fopen(tmp, "w");
    if (out == NULL) { perror(tmp); fclose(in); return 1; }
    while ((ch = fgetc(in)) != EOF) {
        if (lineno != target)
            fputc(ch, out);
        if (ch == '\n')
            lineno++;
    }
    int failed = ferror(in) || ferror(out);
    fclose(in);
    if (fclose(out) != 0 || failed) { remove(tmp); return 1; }
    if (rename(tmp, path) != 0) {
        perror("rename"); remove(tmp); return 1;
    }
    return 0;
}
```

</details>

With `todo.txt` holding the lines `buy milk`, `call the bank` and `water the plants`, the program leaves `buy milk` and `water the plants`, and no `todo.txt.tmp` remains.

![Step 1 copies todo.txt to todo.txt.tmp without line 2, step 2 closes the copy, step 3 renames it over todo.txt](figures/temp-rename.svg)

*Figure 4. Write the new version under a temporary name, close it, and only then rename it over the original.*

`remove(name)` deletes a file and `rename(old, new)` renames one; both return 0 on success. On POSIX systems, `rename` onto an existing name replaces that file in one indivisible step when both names are on the same file system, which is why the temporary file lives in the same directory: other programs see either the complete old file or the complete new one. Until `rename` runs the original is untouched, so a crash or a failed write loses nothing. Removing the original first and then renaming opens a window in which neither file has the real name.

> [!DEEPER] Going deeper: rename, tmpfile and durability
> - If a file named `new` already exists, the C standard leaves the result of `rename` implementation-defined. POSIX replaces the file; Microsoft's C library fails with an error.
> - `tmpfile()` opens an anonymous scratch file with `"wb+"` that disappears when it is closed. `tmpnam` only invents a name, which another program can take first; POSIX `mkstemp` creates and opens a unique file in one step.
> - A successful `fclose` means the data reached the operating system, which may hold it in memory for a while. A program that must survive a power failure calls POSIX `fsync` before `rename`, as [fflush and what it promises](/inputouput-in-c#fflush) describes.

## Project: a Caesar cipher for text files {#caesar}

A Caesar cipher replaces each letter with the letter a fixed number of places further along the alphabet, wrapping from Z back to A: with a shift of 3, A becomes D and Y becomes B, and decryption shifts back. With only 26 possible keys it offers no secrecy, but it makes a complete small file tool. It is called as `caesar e|d SHIFT INPUT OUTPUT`, with `e` to encrypt and `d` to decrypt; any other call, including `caesar -h`, prints the usage line on standard error and exits with status 1.

The shift may be any integer that fits in a `long`, negative ones included, so the program reduces it to a key $k$ between 0 and 25; decrypting with key $k$ is encrypting with $26 - k$. In C, `%` takes the sign of the dividend, as [Arithmetic and Assignment](/what-handles-operations-in-c#true-modulo) showed, so `-23 % 26` is -23 and a negative result needs 26 added:

$$
\begin{aligned}
k &= s \,\%\, 26 &&\text{in } -25 \ldots 25\\
k &\leftarrow k + 26 &&\text{if } k < 0\\
k_{\text{dec}} &= (26 - k) \,\%\, 26
\end{aligned}
$$

A shift of $-23$ gives $k = -23 + 26 = 3$, the same key as a shift of 3. A letter's index plus $k$ is then at most $25 + 25 = 50$, so one `%` brings it back into the alphabet:

```c title="caesar.c (key part)"
/* Shift one character by k places, 0 <= k < 26. */
static int shift_char(int ch, int k) {
    if (ch >= 'A' && ch <= 'Z')
        return 'A' + (ch - 'A' + k) % 26;
    if (ch >= 'a' && ch <= 'z')
        return 'a' + (ch - 'a' + k) % 26;
    return ch;
}
```

<details><summary>Full program</summary>

```c title="caesar.c"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Shift one character by k places, 0 <= k < 26. */
static int shift_char(int ch, int k) {
    if (ch >= 'A' && ch <= 'Z')
        return 'A' + (ch - 'A' + k) % 26;
    if (ch >= 'a' && ch <= 'z')
        return 'a' + (ch - 'a' + k) % 26;
    return ch;
}

static int usage(const char *prog) {
    fprintf(stderr, "usage: %s e|d SHIFT INPUT OUTPUT\n", prog);
    return EXIT_FAILURE;
}

int main(int argc, char *argv[]) {
    if (argc != 5 || strlen(argv[1]) != 1 ||
        strchr("ed", argv[1][0]) == NULL)
        return usage(argv[0]);
    char *end;
    errno = 0;
    long shift = strtol(argv[2], &end, 10);
    if (end == argv[2] || *end != '\0' || errno == ERANGE)
        return usage(argv[0]);
    int k = (int)(shift % 26);           /* -25 .. 25 */
    if (k < 0)
        k += 26;                         /* 0 .. 25 */
    if (argv[1][0] == 'd')
        k = (26 - k) % 26;               /* the inverse shift */

    FILE *in = fopen(argv[3], "r");
    if (in == NULL) { perror(argv[3]); return EXIT_FAILURE; }
    FILE *out = fopen(argv[4], "w");
    if (out == NULL) {
        perror(argv[4]); fclose(in); return EXIT_FAILURE;
    }
    int ch;
    while ((ch = fgetc(in)) != EOF)
        if (fputc(shift_char(ch, k), out) == EOF)
            break;
    int failed = ferror(in) || ferror(out);
    fclose(in);
    if (fclose(out) != 0)
        failed = 1;
    if (failed) {
        fprintf(stderr, "%s: I/O error\n", argv[0]);
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}
```

</details>

`strtol` sets `end` to the first character it did not use, so `3x` or an empty shift is rejected, and it sets `errno` to `ERANGE` when the number does not fit in a `long`, so an out-of-range shift is rejected too. The length check before `strchr("ed", ...)` matters because `strchr` would also find the terminating `'\0'`. The program checks the stream flags and `fclose` before reporting success.

Encrypting `msg.txt` with shift 3 turns `Attack at dawn, 10 AM!` into `Dwwdfn dw gdzq, 10 DP!` and `Meet at the old mill.` into `Phhw dw wkh rog ploo.`; decrypting with shift 3 gives back a file identical to the original byte for byte. Shifts of -23 and 29 produce exactly the same encrypted file as 3, and `d -3` produces the same file as `e 3`.

> [!DEEPER] Going deeper: letters, ctype.h and character sets
> - The C standard guarantees consecutive codes only for the digits `'0'` to `'9'`. `shift_char` relies on the consecutive letters of ASCII and UTF-8; EBCDIC, used on IBM mainframes, has gaps after I and after R. A fully portable version looks the character up in the string `"ABCDEFGHIJKLMNOPQRSTUVWXYZ"` with `strchr`.
> - `isalpha` and `isupper` depend on the locale and may accept letters outside A to Z. Their argument must be an `unsigned char` value or `EOF`, as [The String and Character Libraries](/string-functions-and-text-processing#unsigned-char) explained; a negative plain `char` is undefined behaviour.
> - `atoi` cannot report `3x`, and its behaviour on overflow is undefined. `strtol` reports both.

<Quiz id="q8" />

## Practice problems {#practice}

In each program, check every `fopen`, use an `int` for characters, and decide in advance what happens with long lines and a missing final newline.

**Problem 1: word count.** A first attempt at counting the words of a text file counts every space, tab and newline. Why is that wrong, and what is the correct method?

> [!SOLUTION] Show solution
> 1. Counting separators goes wrong with double spaces, blank lines, leading spaces or a missing final newline. Take a file of three lines, where ␣ stands for a space, → for a tab and ↵ for a newline: the first line is `␣␣two␣␣spaces→and␣a␣tab↵`, the second is just `↵`, and the third, `no␣final␣newline`, has no newline at its end. The file has 8 words, and counting separators gives 11.
> 2. Count word starts instead, with a flag `in_word`: whitespace clears the flag, and any other character with the flag clear starts a word, so add 1 and set the flag.
> 3. For the file above the count is 8, as `wc -w` reports. `isspace` accepts the `int` from `fgetc` directly.
>
> <details><summary>Full program</summary>
>
> ```c title="wc.c"
> #include <ctype.h>
> #include <stdio.h>
>
> int main(int argc, char *argv[]) {
>     if (argc != 2) {
>         fprintf(stderr, "usage: %s FILE\n", argv[0]);
>         return 1;
>     }
>     FILE *in = fopen(argv[1], "r");
>     if (in == NULL) { perror(argv[1]); return 1; }
>     long words = 0;
>     int ch, in_word = 0;
>     while ((ch = fgetc(in)) != EOF) {
>         if (isspace(ch))
>             in_word = 0;
>         else if (!in_word) {             /* a word starts here */
>             in_word = 1;
>             words++;
>         }
>     }
>     int failed = ferror(in);
>     fclose(in);
>     if (failed) { perror(argv[1]); return 1; }
>     printf("%ld words\n", words);
>     return 0;
> }
> ```
>
> </details>

**Problem 2: byte frequency.** A program counts how often each byte value occurs in a file. Which index should its frequency array use, and how large must it be?

> [!SOLUTION] Show solution
> 1. Declare `long count[256] = {0};` and read with `int ch = fgetc(in)`. Every value other than `EOF` lies in 0 to 255, so `count[ch]++` is always in bounds.
> 2. Indexing with a plain `char` is a bug: where `char` is signed, the byte 0xe9 (é in Latin-1) is -23, and `count[-23]` writes outside the array.
> 3. Open the input with `"rb"` and print each value as a number, since many bytes do not print visibly.

**Problem 3: line numbers and search.** One program prints each line of a file with its number, another prints the lines that contain a word. What goes wrong when they are written with `char line[100]` and `fgets`, and how is it fixed?

> [!SOLUTION] Show solution
> 1. A line longer than the buffer arrives in pieces, so number the lines as `numlines.c` does: start a new number only after a piece that ended in `'\n'`.
> 2. In the search, a word that straddles two pieces is found in neither. Read each line completely into a growing heap buffer, or reject lines longer than the buffer.
> 3. `strstr(line, "cat")` also matches inside `concatenate`, so a word search checks that the characters around the match are not letters.

**Problem 4: four small tools.** Copy any file, text or binary; concatenate two files into a third; delete line $n$, given on the command line; print `staff.csv` sorted by salary. Which of the chapter's programs does each one adapt?

> [!SOLUTION] Show solution
> 1. Copy and concatenation are `copy_block.c`, with its read loop run over one or two input streams.
> 2. Line deletion is `delline.c` with $n$ taken from `argv[1]` by `strtol`.
> 3. The report reads the rows as `csv.c` does into a growing heap array of structures and sorts them with `qsort` and a comparator, as [Function Pointers and Callbacks](/function-pointers-are-easy#qsort) shows.

**Problem 5: record manager.** Design the file handling of a program that adds, lists, searches, modifies and deletes `struct` records in a binary file.

> [!SOLUTION] Show solution
> 1. Open the file with `"r+b"`, or create it with `"w+b"` if it does not exist yet.
> 2. To add, `fseek(f, 0, SEEK_END)` and `fwrite`. To list or search, `rewind(f)` and `fread` until it returns 0. To modify, follow `update.c`.
> 3. To delete, `rewind`, copy the other records to a temporary file, close both, `rename` and reopen with `"r+b"`. A function that closes the caller's `FILE *` must hand back the new stream, or the caller keeps using a closed one.
> 4. Read names with a field width, such as `scanf("%29s", r.name)` for a 30-byte array, and check every `scanf` return value.

**Problem 6: whole files and a portable format.** Write a function that reads a whole stream into one heap block, and then store the students in a format that does not depend on the compiler's structure layout.

> [!SOLUTION] Show solution
> 1. The stream may be a pipe, so its size is unknown. The loader starts with 256 bytes, lets `fread` fill the free space, and doubles the block with the `realloc` pattern from [Dynamic Memory](/dynamic-memory-in-c#realloc) when it is full, keeping one byte for a `'\0'`. It reports 62 bytes for `poem.txt` and all 67,108,864 bytes of a 64 MiB file.
> 2. For the portable format, fix every field's size and byte order: 30 bytes of name, the roll number as 4 bytes with the least significant first, and the marks as a whole number of hundredths in 4 more bytes, so no floating-point format is involved. Each record is
>
>    $$
>    30 + 4 + 4 = 38 \text{ bytes}
>    $$
>
>    with no padding, and three students take 114 bytes on every machine.
> 3. Roll 101 becomes the bytes `65 00 00 00`, and 88.50 becomes 8850 = 0x2292, stored as `92 22 00 00`. The reader rebuilds each number with shifts, so the byte order of the machine does not matter, and it terminates the name itself in case the file is damaged.
>
> <details><summary>Full program: slurp.c</summary>
>
> ```c title="slurp.c"
> #include <stdio.h>
> #include <stdlib.h>
>
> /* Read all of a stream into a heap block ending in '\0'. */
> static char *slurp(FILE *in, size_t *len) {
>     size_t cap = 256, n = 0, got;
>     char *buf = malloc(cap);
>     if (buf == NULL) return NULL;
>     while ((got = fread(buf + n, 1, cap - 1 - n, in)) > 0) {
>         n += got;
>         if (n == cap - 1) {              /* full: double it */
>             char *t = realloc(buf, 2 * cap);
>             if (t == NULL) { free(buf); return NULL; }
>             buf = t;
>             cap *= 2;
>         }
>     }
>     if (ferror(in)) { free(buf); return NULL; }
>     buf[n] = '\0';
>     *len = n;
>     return buf;
> }
>
> int main(int argc, char *argv[]) {
>     if (argc != 2) return 2;
>     FILE *in = fopen(argv[1], "rb");
>     if (in == NULL) { perror(argv[1]); return 1; }
>     size_t len;
>     char *text = slurp(in, &len);
>     fclose(in);
>     if (text == NULL) { fprintf(stderr, "read failed\n"); return 1; }
>     size_t lines = 0;
>     for (size_t i = 0; i < len; i++)
>         lines += text[i] == '\n';
>     printf("%zu bytes, %zu newlines\n", len, lines);
>     free(text);
>     return 0;
> }
> ```
>
> </details>
>
> <details><summary>Full program: portable.c</summary>
>
> ```c title="portable.c"
> #include <stdint.h>
> #include <stdio.h>
> #include <string.h>
>
> struct student { char name[30]; int roll; float marks; };
>
> /* Store v as 4 bytes, least significant first. */
> static int put_u32(FILE *f, uint32_t v) {
>     for (int i = 0; i < 4; i++)
>         if (fputc((int)((v >> (8 * i)) & 0xFF), f) == EOF)
>             return -1;
>     return 0;
> }
>
> static int get_u32(FILE *f, uint32_t *v) {
>     uint32_t r = 0;
>     for (int i = 0; i < 4; i++) {
>         int c = fgetc(f);
>         if (c == EOF) return -1;
>         r |= (uint32_t)c << (8 * i);
>     }
>     *v = r;
>     return 0;
> }
>
> /* Format: 30 name bytes, roll, marks in hundredths. 38 bytes. */
> static int put_student(FILE *f, const struct student *s) {
>     if (fwrite(s->name, 1, sizeof s->name, f) != sizeof s->name)
>         return -1;
>     if (put_u32(f, (uint32_t)s->roll) != 0) return -1;
>     return put_u32(f, (uint32_t)(s->marks * 100 + 0.5f));
> }
>
> static int get_student(FILE *f, struct student *s) {
>     uint32_t roll, hundredths;
>     if (fread(s->name, 1, sizeof s->name, f) != sizeof s->name)
>         return -1;
>     if (get_u32(f, &roll) != 0 || get_u32(f, &hundredths) != 0)
>         return -1;
>     s->name[sizeof s->name - 1] = '\0';  /* never trust the file */
>     s->roll = (int)roll;
>     s->marks = (float)hundredths / 100;
>     return 0;
> }
>
> int main(void) {
>     struct student in[3] = {
>         {"Asha", 101, 88.5f}, {"Ben", 102, 72.0f},
>         {"Chen", 103, 91.25f}
>     };
>     FILE *f = fopen("students.dat", "wb");
>     if (f == NULL) { perror("students.dat"); return 1; }
>     for (int i = 0; i < 3; i++)
>         if (put_student(f, &in[i]) != 0) { fclose(f); return 1; }
>     if (fclose(f) != 0) return 1;
>
>     f = fopen("students.dat", "rb");
>     if (f == NULL) { perror("students.dat"); return 1; }
>     struct student s;
>     memset(&s, 0, sizeof s);
>     while (get_student(f, &s) == 0)
>         printf("%-5s %d %5.2f\n", s.name, s.roll, s.marks);
>     printf("file size %ld bytes\n", ftell(f));
>     fclose(f);
>     return 0;
> }
> ```
>
> </details>

## Exercise: make mycat read standard input {#exercise-stdin}

The real `cat` reads standard input when given no file names, and treats the name `-` as standard input. Change `mycat.c` to do both. Which stream must the program avoid closing?

> [!SOLUTION] Show solution
> 1. `stdin` is already an open `FILE *`. If `argc` is 1, call `copy(stdin, stdout)` once, without any `fopen`, and return `EXIT_FAILURE` if it fails.
> 2. Inside the loop, compare each name with `strcmp(argv[i], "-") == 0` (include `<string.h>`). For `-`, use `in = stdin` instead of calling `fopen`.
> 3. After copying, call `fclose(in)` only when `in != stdin`. If the program closed `stdin`, a second `-` on the same command line would use a closed stream, which is undefined behaviour.
> 4. Even with `stdin` left open, a second `-` reads nothing, because the end-of-file flag set by the first is sticky. Calling `clearerr(stdin)` before each use lets a user at a terminal type a second block of input.

[Libraries and Linking](/what-is-the-c-library) looks at what the standard library is, where its code lives, and how a program uses libraries beyond it, such as zlib for compressing the files you now know how to write.
