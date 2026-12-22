---
title: "The xv6 Shell I: Reading and Parsing a Command Line"
slug: "xv6-shell-parsing"
date: "2026-12-22"
updated: "2026-12-22"
description: "How the xv6 shell reads a line and turns it into a tree of commands: getcmd, the five node types, the grammar, gettoken and peek, the recursive-descent parsing functions, and nulterminate, which ends the strings only after the whole line has been parsed."
tags: [xv6, risc-v, shell, parsing, recursive-descent, grammar, user-programs]
series: "xv6"
series_order: 33
teaches: [xv6-sh-command-structs, xv6-sh-grammar, xv6-gettoken-peek, xv6-sh-recursive-descent, xv6-nulterminate]
mentions: [shell-prompt]
prerequisites: [xv6-pipes, introduction-to-the-gnulinux-command-line, having-fun-with-parsers]
merged_from: []
---

When you type `cat < in | grep x > out ; echo done &` at the xv6 prompt and press Enter, the shell receives a string of characters. Before it can run anything, it has to work out what the string means: which words name programs and which are their arguments, which file replaces standard input, which two commands the pipe connects, and which part runs in the background. This chapter reads the half of `user/sh.c` that answers these questions. That code reads a line, cuts it into tokens, and builds a tree of small structures that describes the command. [The next chapter](/xv6-shell-running-commands) walks the tree and runs it with `fork()`, `exec()`, `pipe()` and `dup()`.

The shell is an ordinary user program with no special privileges. What a shell is for, and how you use one, is covered in [the command-line chapter](/introduction-to-the-gnulinux-command-line); here the subject is how a small one is built. Its parser is also a compact example of recursive descent, the parsing method explained in [the parsers chapter](/having-fun-with-parsers).

**Prerequisites:** [the console driver](/xv6-console-and-uart) for how a typed line reaches a program, [fork, exit and wait](/xv6-fork-exit-wait-kill), [file descriptors](/xv6-file-descriptors) and [pipes](/xv6-pipes#sys-pipe), whose objects the pipe nodes of this chapter will later create.

## Reading a line: getcmd() {#getcmd}

The shell's `main()` repeats one step: read a line, run it, wait for it to finish. Reading is done by `getcmd()`:

```c id="getcmd-up"
int
getcmd(char *buf, int nbuf)
{
  write(2, "$ ", 2);
  memset(buf, 0, nbuf);
  gets(buf, nbuf);
  if (buf[0] == 0) // EOF
    return -1;
  return 0;
}
```

From [`getcmd()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/user/sh.c#L134-L143).

`getcmd()` writes the prompt `$ ` to file descriptor 2, standard error, clears the buffer, and calls `gets()` from the user library. [`gets()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/user/ulib.c#L69-L85) reads one byte at a time with `read(0, &c, 1)` and stops after it has stored a newline or a carriage return, or when only one byte of the buffer is left, which it uses for the terminating zero. The newline stays in the buffer, and the parser treats it as whitespace. One system call per byte would be slow for a file, but typed input arrives slowly anyway. The console driver does not return anything until the user presses Enter ([consoleread()](/xv6-console-and-uart#consoleread)), so the first `read()` waits for the whole line and the others return at once.

The buffer is `static char buf[100]` in `main()`, so a line holds at most 99 characters, the newline included. A longer line is not an error. `gets()` stops after 99 bytes, and the rest of the line stays in the console's buffer, where the next call to `getcmd()` finds it as if it were a new command. When the user types Ctrl-D at the start of a line, `read()` returns 0, `gets()` stores nothing, `buf[0]` is zero, and `getcmd()` returns -1. The shell then leaves its loop and exits, and `init`, which waits for the shell, starts a new one.

The loop in `main()` ([`user/sh.c`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/user/sh.c#L159-L176); [the shell's main loop](xv6:concept/shell-prompt) on the xv6 site) skips leading spaces and tabs and ignores a line that is empty apart from its newline. A line that begins with `cd` followed by a space is handled by the shell itself, because a change of directory must happen in the shell's own process; [the next chapter explains why](/xv6-shell-running-commands#cd). Every other line goes to a child, made by `fork1()`, a wrapper that calls `fork()` and panics if it fails. If `fork1()` returns 0, the child calls `runcmd(parsecmd(cmd))`, and the parent calls `wait(0)`. The next chapter reads [the whole loop](/xv6-shell-running-commands#main-loop).

The parsing happens in the child, after `fork1()`, and this has two consequences. First, a syntax error calls the shell's own `panic()`, which prints a message on standard error and calls `exit(1)`. Only the child ends, and the parent prints the next prompt. Second, the parse tree needs no clean-up. Its nodes are allocated with `malloc()` and never freed: the child either calls `exec()`, which replaces its whole memory, or exits, which frees it. The parent never sees the tree.

![Two lanes, the shell and its child. In the shell: getcmd prints the prompt and fills buf with the line, then fork1 creates the child and the shell waits. In the child, which starts with its own copy of buf: parsecmd builds a tree of nodes whose strings point into the copy of buf, then runcmd walks the tree, and exec replaces the child's memory, or the child exits. When the child has gone, wait returns in the shell and getcmd prints the next prompt.](figures/line-life.svg)

*Figure 1. The life of one command line. The parse tree exists only in the child, built on the child's copy of the buffer.*

## Five kinds of node {#nodes}

The parser's output is a tree. Each node is one of five structures, and every structure begins with the same field:

```c id="nodes-a-up"
// Parsed command representation
#define EXEC  1
#define REDIR 2
#define PIPE  3
#define LIST  4
#define BACK  5

#define MAXARGS 10

struct cmd {
  int type;
};

struct execcmd {
  int type;
  char *argv[MAXARGS];
  char *eargv[MAXARGS];
};
```

From [`user/sh.c`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/user/sh.c#L7-L24).

The first field, `type`, says which of the five structures a node really is. Code that walks the tree holds every node through a `struct cmd *`, reads `type` through that view, and then casts the pointer to the right structure. This works because the first member of a C structure sits at offset 0, so `type` is found at the same place whatever the node. It is how C programs get the effect of a base class and its subclasses.

An `execcmd` is a simple command such as `grep x`: a program name and its arguments. `argv[i]` points at the first character of the i-th word and `eargv[i]` at the byte just after it. Both point into the line the user typed; the parser copies no text. The array has `MAXARGS` slots, which is 10, and the slot after the last word must hold a null pointer, so a command has at most nine words: the program name and eight arguments.

```c id="nodes-b-up"
struct redircmd {
  int type;
  struct cmd *cmd;
  char *file;
  char *efile;
  int mode;
  int fd;
};

struct pipecmd {
  int type;
  struct cmd *left;
  struct cmd *right;
};

struct listcmd {
  int type;
  struct cmd *left;
  struct cmd *right;
};

struct backcmd {
  int type;
  struct cmd *cmd;
};
```

From [`user/sh.c`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/user/sh.c#L26-L50).

A `redircmd` wraps another command and says that, before that command runs, file descriptor `fd` (0 or 1) is to be replaced by the file named between `file` and `efile`, opened with the flags in `mode`. A `pipecmd` connects the standard output of `left` to the standard input of `right`. A `listcmd`, written with `;`, runs `left` and then `right`. Its fields are the same as a `pipecmd`'s; only the type differs. A `backcmd`, written with `&`, runs `cmd` without waiting for it.

Each structure has a constructor. They all follow the same pattern, shown here for `redircmd()`:

```c id="redircmd-up"
struct cmd *
redircmd(struct cmd *subcmd, char *file, char *efile, int mode, int fd)
{
  struct redircmd *cmd;

  cmd = malloc(sizeof(*cmd));
  memset(cmd, 0, sizeof(*cmd));
  cmd->type = REDIR;
  cmd->cmd = subcmd;
  cmd->file = file;
  cmd->efile = efile;
  cmd->mode = mode;
  cmd->fd = fd;
  return (struct cmd *)cmd;
}
```

From [`redircmd()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/user/sh.c#L212-L226).

The constructor allocates the node, fills it with zeros, sets the fields and returns the node as a `struct cmd *`. Zeroing matters most for `execcmd()`, which sets only `type`: every `argv` and `eargv` slot starts as a null pointer. None of the constructors checks whether `malloc()` returned a null pointer. With a line of at most 99 characters the tree is small, and the user heap grows on demand, so in practice the allocation does not fail.

> [!DEEPER] Going deeper
> On RV64 an `int` is 4 bytes and a pointer is 8, aligned to 8. After `type` come 4 bytes of padding, so every pointer field starts at offset 8. An `execcmd` takes $8 + 10 \times 8 + 10 \times 8 = 168$ bytes, a `redircmd` $8 + 3 \times 8 + 4 + 4 = 40$, a `pipecmd` or `listcmd` $8 + 2 \times 8 = 24$, and a `backcmd` 16. The user library's `malloc()` adds a 16-byte header to each block and rounds up to a multiple of 16 bytes ([umalloc.c](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/user/umalloc.c)). The `struct cmd` view of a node is only 4 bytes long, which is fine: the walker reads only `type` through it and casts before touching anything else.

<Quiz id="q1" />

## The grammar {#grammar}

A grammar lists the forms a command line may take. Each rule names a form and says what it is made of. In the rules below, text in quotes stands for itself, `{ x }` means x repeated zero or more times, `[ x ]` means x is optional, and a bar between alternatives means one or the other. These rules are read off the code of `sh.c`:

```text id="grammar"
line   = pipe { "&" } [ ";" line ]
pipe   = exec [ "|" pipe ]
exec   = block | redirs { word redirs }
block  = "(" line ")" redirs
redirs = { ( "<" | ">" | ">>" ) word }
```

Recursive descent turns each rule into a function that reads the text its rule describes and returns the tree for that text. The functions call each other as the rules refer to each other: `parseline()` calls `parsepipe()`, which calls `parseexec()`, which calls `parseblock()` for a parenthesized group and `parseredirs()` for redirections, and `parseblock()` calls `parseline()` again for the text inside the parentheses. `parsecmd()` sits on top and checks that the whole line was used.

![Five boxes, one per parsing function, each with the rule it implements and the node it builds. parsecmd calls parseline, which handles ampersand and semicolon and builds backcmd and listcmd. parseline calls parsepipe, which handles the bar and builds pipecmd; parsepipe calls itself for the right side. parsepipe calls parseexec, which reads words and builds execcmd; parseexec calls parseredirs, which handles less-than, greater-than and double greater-than and builds redircmd, and parseblock, which handles parentheses. parseblock calls parseline for the inside, and parseredirs after the closing parenthesis.](figures/grammar.svg)

*Figure 2. The parsing functions, the rule each one implements, and the nodes it builds. The arrows are calls; the loop from parseblock back to parseline is what lets groups nest.*

The nesting of the rules fixes how tightly each operator binds. A pipe is built from single commands, so `|` binds most tightly. The `&` in `line` applies to a whole pipeline, so `a | b &` runs the pipeline `a | b` in the background. The `;` is the loosest: it separates complete pipelines. Parentheses override all of this, since a block is a whole line in a place where a single command may stand, as in `(a ; b) | c`.

The rules for `pipe` and `line` call themselves on their right side. This makes both operators group to the right: `a | b | c` is a pipe whose right side is the pipe `b | c`, and `a ; b ; c` is a list whose right side is the list `b ; c`. For these two operators the grouping does not change what the command does, since a chain of three commands joined by pipes is the same chain however it is grouped.

The rule for `line` allows only `;` after the last `&`. In xv6, `a & b` is therefore a syntax error, although every Unix shell accepts it and starts `a` in the background before running `b`. The xv6 spelling is `a & ; b`. The lab at the end of this chapter prints the trees of both forms.

> [!DEEPER] Going deeper
> The POSIX shell grammar is much larger. In POSIX, `&` and `;` both end a command in a list, so `a & b` is legal. A digit written right before a redirection operator, as in `2> err`, names the file descriptor to redirect, and redirections are carried out from left to right, so in `echo a > p > q` the output goes to `q`. Quotes and backslashes remove the special meaning of characters, and the shell expands `$` variables and `*` patterns. The xv6 shell has none of these.

<Quiz id="q2" />

## Cutting the line into tokens: gettoken() {#gettoken}

Apart from `peek()`, described in the next section, the parsing functions read the line only through `gettoken()`, which returns one token per call. [Two strings](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/user/sh.c#L268-L269) define the character classes: the whitespace characters `" \t\r\n\v"` and the seven symbols `"<|>&;()"`.

```c id="gettoken-a-up"
int
gettoken(char **ps, char *es, char **q, char **eq)
{
  char *s;
  int ret;

  s = *ps;
  while (s < es && strchr(whitespace, *s))
    s++;
  if (q)
    *q = s;
  ret = *s;
  switch (*s) {
  case 0:
    break;
  case '|':
  case '(':
  case ')':
  case ';':
  case '&':
  case '<':
    s++;
    break;
```

The first part of `gettoken()`, from [`user/sh.c`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/user/sh.c#L271-L293).

`ps` points to the caller's cursor, a `char *` that marks how far the line has been read, and `es` points to the zero byte at the end of the line. `gettoken()` skips whitespace, records where the token starts in `*q`, and looks at the first character. Its return value is that character for the one-character symbols `|`, `(`, `)`, `;`, `&` and `<`. At the end of the line the character is the zero byte, so the return value is 0. The greater-than sign and words need more work:

```c id="gettoken-b-up"
  case '>':
    s++;
    if (*s == '>') {
      ret = '+';
      s++;
    }
    break;
  default:
    ret = 'a';
    while (s < es && !strchr(whitespace, *s) && !strchr(symbols, *s))
      s++;
    break;
  }
  if (eq)
    *eq = s;

  while (s < es && strchr(whitespace, *s))
    s++;
  *ps = s;
  return ret;
}
```

The rest of `gettoken()`, from [`user/sh.c`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/user/sh.c#L294-L314). Full function: [`gettoken()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/user/sh.c#L271-L314).

The xv6 site's page for [gettoken()](xv6:user/sh.c#gettoken) shows the same function with notes on each line. A `>` followed directly by another `>` becomes a single token. Its return value cannot be the two characters `>>`, so `gettoken()` returns `'+'` instead. With a space between them, `> >` is two separate `>` tokens. Every other character starts a word, and `gettoken()` returns `'a'`. A word runs until whitespace, a symbol, or the end of the line. Nothing else is special: there are no quotes, no backslash escapes, no `$` variables and no `*` patterns. The input `"a b"` is the two words `"a` and `b"`, and a `|` between quotes still ends a word.

At the end, `*eq` receives the position just after the token, `gettoken()` skips the whitespace that follows, and `*ps` moves on to the start of the next token. So four things come back: the kind of token as the return value, its text between `*q` and `*eq`, and the advanced cursor. A caller that needs only the kind passes 0 for `q` and `eq`.

Each loop tests `s < es` before calling `strchr()`, because of the zero byte at the end of the line. xv6's own [`strchr()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/user/ulib.c#L60-L67) stops at the terminating zero of the string it searches, so `strchr(whitespace, 0)` returns a null pointer: to xv6 the zero is neither whitespace nor a symbol. Without the bound, the loop that reads a word would therefore take the zero as part of the word and run past the end of the line. The C standard's `strchr()` behaves the other way: it counts the terminating zero as part of the string, and with it the whitespace loops would be the ones to run past the end. With the bound, the code is correct with either version.

![The line cat, less-than, in, bar, grep x, greater-than, out, semicolon, echo done, ampersand, newline, drawn as a row of tokens. Under each token is the value gettoken returns: the letter a for each of the words cat, in, grep, x, out, echo and done; the character itself for less-than, bar, greater-than, semicolon and ampersand; and 0 at the end of the line. Arrows from q and eq of the word grep mark its first character and the space after it.](figures/tokens.svg)

*Figure 3. The tokens of the chapter's example line and what `gettoken()` returns for each. For a word, `q` and `eq` mark its first character and the byte after it.*

**Problem.** List the tokens of `cat<in>>out` in order, with the value `gettoken()` returns for each.

> [!SOLUTION] Show solution
>
> 1. `c` is neither whitespace nor a symbol, so a word starts. It runs until the symbol `<`: the word `cat`, return value `'a'`.
> 2. `<` is a one-character symbol: return value `'<'`.
> 3. `in` is a word that ends at `>`: return value `'a'`.
> 4. `>` is followed directly by `>`, so the two become one token: return value `'+'`.
> 5. `out` is a word that ends at the newline: return value `'a'`.
> 6. After the newline only the end of the line is left: return value 0.
>
> No spaces are needed. A symbol always ends a word, so `cat<in>>out` gives the same tokens as `cat < in >> out`.

## Looking ahead: peek() {#peek}

A parser often has to know what comes next before it decides what to do. `peek()` gives it that look without taking the token:

```c id="peek-up"
int
peek(char **ps, char *es, char *toks)
{
  char *s;

  s = *ps;
  while (s < es && strchr(whitespace, *s))
    s++;
  *ps = s;
  return *s && strchr(toks, *s);
}
```

From [`peek()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/user/sh.c#L316-L326).

`peek()` skips whitespace, stores the new position in `*ps`, and returns true if the next character is one of the characters in `toks`. It never moves past that character, so the token is still there for `gettoken()` to take. The test `*s &&` handles the end of the line. The C standard's `strchr(toks, 0)` finds the terminating zero of `toks` and would report a match. xv6's `strchr()` returns a null pointer there, so in xv6 the test is a safeguard that keeps `peek()` correct with either version. Because `peek()` looks at a single character, `peek(ps, es, ">")` is also true in front of `>>`; `gettoken()` then decides between the two. A call with an empty `toks` always returns 0, but it still skips the whitespace, and `parsecmd()` uses it for exactly that.

<Quiz id="q3" />

## The parsing functions {#parsers}

All parsing functions take `char **ps` and `char *es`. The cursor is a single `char *` that belongs to `parsecmd()`; each function receives its address, and every call to `gettoken()` or `peek()` moves it forward. That is how the functions share their progress through the line without returning positions to each other.

### parsecmd(): the whole line {#parsecmd}

```c id="parsecmd-up"
struct cmd *
parsecmd(char *s)
{
  char *es;
  struct cmd *cmd;

  es = s + strlen(s);
  cmd = parseline(&s, es);
  peek(&s, es, "");
  if (s != es) {
    fprintf(2, "leftovers: %s\n", s);
    panic("syntax");
  }
  nulterminate(cmd);
  return cmd;
}
```

From [`parsecmd()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/user/sh.c#L333-L348).

`parsecmd()` sets `es` to the zero byte after the line, lets `parseline()` read as much as the grammar allows, and skips the whitespace that is left. If the cursor has not reached `es`, part of the line did not fit the grammar. The shell prints that part after `leftovers:` and panics. Otherwise `nulterminate()` turns the words into C strings, as described in [its own section](#nulterminate), and the tree is returned. The annotated [parsecmd()](xv6:user/sh.c#parsecmd) on the xv6 site is a good place to start reading the parser as a whole.

### parseline() and parsepipe(): &, ; and | {#parseline}

```c id="parseline-up"
struct cmd *
parseline(char **ps, char *es)
{
  struct cmd *cmd;

  cmd = parsepipe(ps, es);
  while (peek(ps, es, "&")) {
    gettoken(ps, es, 0, 0);
    cmd = backcmd(cmd);
  }
  if (peek(ps, es, ";")) {
    gettoken(ps, es, 0, 0);
    cmd = listcmd(cmd, parseline(ps, es));
  }
  return cmd;
}
```

From [`parseline()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/user/sh.c#L350-L365).

`parseline()` reads a pipeline, then wraps it in a `backcmd` for each `&` that follows; `a & &` gives a `backcmd` inside a `backcmd`. If a `;` comes next, it reads the rest of the line with a recursive call and joins the two parts in a `listcmd`. If neither `&` nor `;` follows, it returns, and any text that remains is left over for `parsecmd()` to reject. A `;` at the very end of a line is accepted: the recursive call finds no words and returns an `execcmd` with no words at all, which the next chapter's [`runcmd()`](/xv6-shell-running-commands#runcmd) ends with `exit(1)` without running anything.

```c id="parsepipe-up"
struct cmd *
parsepipe(char **ps, char *es)
{
  struct cmd *cmd;

  cmd = parseexec(ps, es);
  if (peek(ps, es, "|")) {
    gettoken(ps, es, 0, 0);
    cmd = pipecmd(cmd, parsepipe(ps, es));
  }
  return cmd;
}
```

From [`parsepipe()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/user/sh.c#L367-L378).

`parsepipe()` reads one command with `parseexec()` and, if a `|` follows, calls itself for everything after the bar. The recursive call is what makes `a | b | c` group to the right.

<Quiz id="q4" />

### parseexec(): words and redirections {#parseexec}

`parseexec()` reads a simple command, or a parenthesized block:

```c id="parseexec-a-up"
struct cmd *
parseexec(char **ps, char *es)
{
  char *q, *eq;
  int tok, argc;
  struct execcmd *cmd;
  struct cmd *ret;

  if (peek(ps, es, "("))
    return parseblock(ps, es);

  ret = execcmd();
  cmd = (struct execcmd *)ret;

  argc = 0;
  ret = parseredirs(ret, ps, es);
```

The first part of `parseexec()`, from [`user/sh.c`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/user/sh.c#L421-L436).

A `(` hands the work to `parseblock()`. Otherwise `parseexec()` makes an empty `execcmd` and keeps two pointers to it: `cmd`, typed as an `execcmd`, through which it stores words, and `ret`, the node it will return. Before the first word it calls `parseredirs()`, so a line may start with a redirection.

```c id="parseexec-b-up"
  while (!peek(ps, es, "|)&;")) {
    if ((tok = gettoken(ps, es, &q, &eq)) == 0)
      break;
    if (tok != 'a')
      panic("syntax");
    cmd->argv[argc] = q;
    cmd->eargv[argc] = eq;
    argc++;
    if (argc >= MAXARGS)
      panic("too many args");
    ret = parseredirs(ret, ps, es);
  }
  cmd->argv[argc] = 0;
  cmd->eargv[argc] = 0;
  return ret;
}
```

The rest of `parseexec()`, from [`user/sh.c`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/user/sh.c#L437-L452). Full function: [`parseexec()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/user/sh.c#L421-L452).

The loop reads words until the next character is `|`, `)`, `&` or `;`, or the line ends, which `gettoken()` reports with 0. A token that is not a word at this point can only be `(`, because the redirection symbols are taken by `parseredirs()` and the four characters in the `peek()` test stop the loop. So `echo (` panics with `syntax`. Each word's start and end go into the next `argv` and `eargv` slots, and the tenth word triggers `too many args`. After each word, `parseredirs()` runs again, so redirections may stand between words as well as before and after them.

Redirections change `ret` and leave `cmd` alone. Each one wraps the node built so far in a new `redircmd`, while the words keep going into the `execcmd` at the bottom. The function returns `ret`, the outermost wrapper. In `echo a > p > q` the redirection to `q`, the last one in the text, ends up outermost.

```c id="parseredirs-up"
struct cmd *
parseredirs(struct cmd *cmd, char **ps, char *es)
{
  int tok;
  char *q, *eq;

  while (peek(ps, es, "<>")) {
    tok = gettoken(ps, es, 0, 0);
    if (gettoken(ps, es, &q, &eq) != 'a')
      panic("missing file for redirection");
    switch (tok) {
    case '<':
      cmd = redircmd(cmd, q, eq, O_RDONLY, 0);
      break;
    case '>':
      cmd = redircmd(cmd, q, eq, O_WRONLY | O_CREATE | O_TRUNC, 1);
      break;
    case '+': // >>
      cmd = redircmd(cmd, q, eq, O_WRONLY | O_CREATE, 1);
      break;
    }
  }
  return cmd;
}
```

From [`parseredirs()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/user/sh.c#L380-L403).

`parseredirs()` loops while the next character is `<` or `>`. It takes the operator, then demands a word for the file name and panics with `missing file for redirection` if there is none. The operator decides the descriptor and the flags:

- `< file`: token `'<'`, descriptor 0, flags `O_RDONLY`.
- `> file`: token `'>'`, descriptor 1, flags `O_WRONLY`, `O_CREATE` and `O_TRUNC`.
- `>> file`: token `'+'`, descriptor 1, flags `O_WRONLY` and `O_CREATE`.

The `>>` operator is recognised, but xv6 has no `O_APPEND` flag, so it opens the file without truncating it and writes from offset 0 over the old contents. The [file-descriptor chapter's lab](/xv6-file-descriptors#lab) shows the result and adds the missing flag. The only descriptors a redirection can name are 0 and 1, and a digit before the operator is not part of it: in `echo hi 2> f`, the `2` is just another word.

This short session on an unpatched xv6 shows redirections in unusual places:

```text id="redir-out"
$ echo hi>x
$ cat x
hi
$ > y echo first
$ cat y
first
$ echo hi 2> f
$ cat f
hi 2
```

The first command needs no spaces, because `>` ends the word `hi`. In the second, the redirection comes before the program name. In the third, `echo` receives the two arguments `hi` and `2` and writes both into `f`.

### parseblock(): parentheses {#parseblock}

```c id="parseblock-up"
struct cmd *
parseblock(char **ps, char *es)
{
  struct cmd *cmd;

  if (!peek(ps, es, "("))
    panic("parseblock");
  gettoken(ps, es, 0, 0);
  cmd = parseline(ps, es);
  if (!peek(ps, es, ")"))
    panic("syntax - missing )");
  gettoken(ps, es, 0, 0);
  cmd = parseredirs(cmd, ps, es);
  return cmd;
}
```

From [`parseblock()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/user/sh.c#L405-L419).

`parseblock()` takes the `(`, parses a complete line up to the `)`, takes the `)`, and then reads redirections that apply to the whole group. A missing `)` produces `syntax - missing )`. The first test is a safety check that cannot fail when the only caller is `parseexec()`, which has just seen the `(`.

The nesting of redirections and blocks shows up in what runs:

```text id="nest-out"
$ echo a > p > q
$ cat p
a
$ cat q
$ (echo a ; echo b) > z
$ cat z
a
b
```

The redirection to `q` is the outer node, and the next chapter's `runcmd()` [handles the outer node first](/xv6-shell-running-commands#redirection): it opens `q` as standard output, then the inner node closes it again and opens `p`. So `echo` writes into `p`, and `q` is left empty, the reverse of what a POSIX shell does. In the second command, one redirection node wraps the whole list, so both `echo` commands write into `z`.

### The example, step by step {#example}

Here is how the functions parse `cat < in | grep x > out ; echo done &`:

1. `parsecmd()` calls `parseline()`, which calls `parsepipe()`, which calls `parseexec()`.
2. `parseexec()` creates an `execcmd`. `parseredirs()` finds no redirection, and the word `cat` goes into `argv[0]`. The next `parseredirs()` sees `<`, takes it and the word `in`, and wraps the `execcmd` in a `redircmd` for descriptor 0. The loop stops in front of `|`.
3. `parsepipe()` sees `|`, takes it, and calls itself. The inner call parses `grep x > out` in the same way: an `execcmd` with two words, wrapped in a `redircmd` for descriptor 1. It stops in front of `;`, sees no `|`, and returns.
4. The outer `parsepipe()` joins its two sides in a `pipecmd` and returns to `parseline()`.
5. `parseline()` sees no `&` but a `;`. It takes it and calls itself for `echo done &`. The inner call gets an `execcmd` with two words, wraps it in a `backcmd` for the `&`, finds the end of the line, and returns.
6. The outer `parseline()` joins the pipeline and the background command in a `listcmd`. `parsecmd()` finds only the newline left, which is whitespace, so the whole line was used.

![The parse tree. At the root a listcmd. Its left child is a pipecmd whose left child is a redircmd for descriptor 0 from the file in, wrapping the execcmd cat, and whose right child is a redircmd for descriptor 1 to the file out, wrapping the execcmd grep x. The listcmd's right child is a backcmd wrapping the execcmd echo done.](figures/parse-tree.svg)

*Figure 4. The tree for the example line. Operators that bind loosely end up near the root; the commands are the leaves.*

The tree has eight nodes. The operator that binds most loosely, `;`, is at the root, and the programs are the leaves. Reading the tree from the top gives the order in which the next chapter runs the parts: the list runs its left side and then its right side, the pipe starts both of its sides, and each redirection sets up its descriptor before the command inside it runs.

## nulterminate(): ending the strings last {#nulterminate}

When parsing ends, every word is still part of the line. `argv[0]` of `cat` points at the `c`, but the byte after `cat` is a space, so as a C string `argv[0]` would read `cat < in | grep x...` up to the end of the line. `exec()` and `open()` need strings that end with a zero byte. `nulterminate()` writes those zeros:

```c id="nulterminate-up"
struct cmd *
nulterminate(struct cmd *cmd)
{
  int i;
  // ...

  if (cmd == 0)
    return 0;

  switch (cmd->type) {
  case EXEC:
    ecmd = (struct execcmd *)cmd;
    for (i = 0; ecmd->argv[i]; i++)
      *ecmd->eargv[i] = 0;
    break;

  case REDIR:
    rcmd = (struct redircmd *)cmd;
    nulterminate(rcmd->cmd);
    *rcmd->efile = 0;
    break;
  // ...
  }
  return cmd;
}
```

From [`nulterminate()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/user/sh.c#L455-L499).

The function visits the tree in the same shape as the walk that will run it. For an `execcmd` it writes a zero at `eargv[i]` for every word, and for a `redircmd` at `efile`. The other node types only recurse into their children. Each `eargv` points at the byte just after a word, which is whitespace, a symbol, or the newline at the end of the line, so the zero replaces a character that has already been parsed. The whole function, with its cases for pipes, lists and background commands, is on the xv6 site as [nulterminate()](xv6:user/sh.c#nulterminate).

The zeros could not be written earlier. Consider `echo hi>x`. When `gettoken()` returns the word `hi`, `*eq` points at the `>`. If the zero were written then, `peek()` in the next call to `parseredirs()` would find a zero instead of `>`, the redirection would vanish, and `parsecmd()` would find text left after the end it had seen. The parser therefore records each word as a pair of pointers and writes the zeros only once nothing more will be read.

![The buffer holding echo hi greater-than x newline at friendly addresses 1000 to 1009, followed by a zero at 1010, drawn twice: before nulterminate and after it. An execcmd has argv[0] = 1000 and eargv[0] = 1004, argv[1] = 1005 and eargv[1] = 1007; a redircmd has file = 1008 and efile = 1009 and points to the execcmd. After nulterminate the space at 1004, the greater-than sign at 1007 and the newline at 1009 have become zeros, so the strings at 1000, 1005 and 1008 read echo, hi and x.](figures/nulterminate.svg)

*Figure 5. `echo hi>x` in the buffer, before and after `nulterminate()`. The nodes hold pointers into the line, and three zero bytes turn the words into strings in place.*

Keeping pointers into the line has a cost and a benefit. The benefit is that no word is copied and no string is allocated, so there is nothing to free and no limit on a word's length other than the line's. The cost is that the tree depends on the buffer staying as it is. That holds because the child has its own copy of the buffer from `fork()`, and nothing writes to it until the child is gone.

> [!DEEPER] Going deeper
> The pointers stay valid just long enough. When the child runs a program, [kexec()](xv6:kernel/exec.c#kexec) copies each argument string onto the new program's stack, inside the new page table, before it frees the old memory that holds the buffer ([the stack and the argument strings](/xv6-exec#stack)). After a successful `exec()`, the parse tree and the line are gone, and the new program sees its own copies of the words.

<Quiz id="q5" />

## What the parser refuses {#errors}

A line that does not fit the grammar ends in the shell's `panic()`, in the child. This session on an unpatched xv6 shows each kind of refusal:

```text id="errors-out"
$ echo a & echo b
leftovers: echo b

syntax
$ echo 1 2 3 4 5 6 7 8 9
too many args
$ cat <
missing file for redirection
$ (echo a
syntax - missing )
$ echo a"|"b
exec "b failed
```

In the first command, `parseline()` stops after the `&` because no `;` follows, and `parsecmd()` prints what is left. The text left over still contains its newline, and that produces the empty line before `syntax`. The second line has ten words, one more than an `execcmd` can hold. The third has an operator without a file name, and the fourth a group without its `)`. In each case nothing runs, because the child panics before `runcmd()` is called, and the next prompt appears as usual.

The last command parses without error, though not as intended. The quotes are ordinary characters, so the line is the pipeline of `echo a"` and `"b`. The left side writes `a"` into the pipe, and the right side tries to run a program named `"b`, which does not exist. The message comes from `runcmd()` in the right-hand child.

<Quiz id="q6" />

<Quiz id="q7" />

## Lab: printing the parse tree {#lab}

The lab adds a way to see the tree the parser builds. A line that starts with `?` is parsed but not run; instead the child prints the tree, one node per line, indented by depth.

**Read.** [`parsecmd()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/user/sh.c#L333-L348) and [`nulterminate()`](https://github.com/mit-pdos/xv6-riscv/blob/06aad25c735fd3159bdfae5680be4eab7b1668b2/user/sh.c#L455-L499) once more, and predict the tree for each command below before you run it.

**Change.** In `main()`, after the test for a blank line, add a branch for `?`:

```diff id="lab-diff"
@@ -163,6 +164,14 @@
       cmd++;
     if (*cmd == '\n') // is a blank command
       continue;
+    if (cmd[0] == '?') { // print the tree, do not run it
+      if (fork1() == 0) {
+        dump(parsecmd(cmd + 1), 0);
+        exit(0);
+      }
+      wait(0);
+      continue;
+    }
     if (cmd[0] == 'c' && cmd[1] == 'd' && cmd[2] == ' ') {
       // Chdir must be called by the parent, not the child.
       cmd[strlen(cmd) - 1] = 0; // chop \n
```

The new function, named `dump`, goes at the end of `user/sh.c`, with a declaration near the top. It prints the type of the node and, for an `execcmd`, each word in brackets, so that a word that did not end where expected is easy to spot. For a `redircmd` it prints the descriptor, the flags in hexadecimal and the file name.

<details><summary>Full patch</summary>

```diff id="lab-diff-full"
--- a/user/sh.c
+++ b/user/sh.c
@@ -53,6 +53,7 @@
 void panic(char *);
 struct cmd *parsecmd(char *);
 void runcmd(struct cmd *) __attribute__((noreturn));
+void dump(struct cmd *, int);
 
 // Execute cmd.  Never returns.
 void
@@ -163,6 +164,14 @@
       cmd++;
     if (*cmd == '\n') // is a blank command
       continue;
+    if (cmd[0] == '?') { // print the tree, do not run it
+      if (fork1() == 0) {
+        dump(parsecmd(cmd + 1), 0);
+        exit(0);
+      }
+      wait(0);
+      continue;
+    }
     if (cmd[0] == 'c' && cmd[1] == 'd' && cmd[2] == ' ') {
       // Chdir must be called by the parent, not the child.
       cmd[strlen(cmd) - 1] = 0; // chop \n
@@ -497,3 +506,42 @@
   }
   return cmd;
 }
+
+void
+dump(struct cmd *cmd, int depth)
+{
+  struct execcmd *ecmd = (struct execcmd *)cmd;
+  struct redircmd *rcmd = (struct redircmd *)cmd;
+  struct pipecmd *pcmd = (struct pipecmd *)cmd;
+  struct listcmd *lcmd = (struct listcmd *)cmd;
+  struct backcmd *bcmd = (struct backcmd *)cmd;
+
+  for (int i = 0; i < depth; i++)
+    printf("  ");
+  switch (cmd->type) {
+  case EXEC:
+    printf("EXEC");
+    for (int i = 0; ecmd->argv[i]; i++)
+      printf(" [%s]", ecmd->argv[i]);
+    printf("\n");
+    break;
+  case REDIR:
+    printf("REDIR fd %d mode 0x%x [%s]\n", rcmd->fd, rcmd->mode, rcmd->file);
+    dump(rcmd->cmd, depth + 1);
+    break;
+  case PIPE:
+    printf("PIPE\n");
+    dump(pcmd->left, depth + 1);
+    dump(pcmd->right, depth + 1);
+    break;
+  case LIST:
+    printf("LIST\n");
+    dump(lcmd->left, depth + 1);
+    dump(lcmd->right, depth + 1);
+    break;
+  case BACK:
+    printf("BACK\n");
+    dump(bcmd->cmd, depth + 1);
+    break;
+  }
+}
```

</details>

**Run.** Rebuild and boot with `make qemu CPUS=1`, then type the commands at the prompt.

**Observe.**

```text id="tree-out"
$ ? cat < in | grep x > out ; echo done &
LIST
  PIPE
    REDIR fd 0 mode 0x0 [in]
      EXEC [cat]
    REDIR fd 1 mode 0x601 [out]
      EXEC [grep] [x]
  BACK
    EXEC [echo] [done]
$ ? a | b | c
PIPE
  EXEC [a]
  PIPE
    EXEC [b]
    EXEC [c]
$ ? a & ; b
LIST
  BACK
    EXEC [a]
  EXEC [b]
$ ? echo a > p >> q
REDIR fd 1 mode 0x201 [q]
  REDIR fd 1 mode 0x601 [p]
    EXEC [echo] [a]
```

The first tree is Figure 4, eight nodes printed from the root down. The pipeline `a | b | c` nests to the right, and `a & ; b` is a list whose left side runs in the background. In the last tree, the `>>` redirection is outermost because it comes last in the text, and its flags lack the `O_TRUNC` bit, `0x400`, that the inner `>` has.

**Check.** Delete the line `nulterminate(cmd);` from `parsecmd()`, rebuild, and predict what the two commands below print. Then compare:

```text id="nonul-out"
$ ? echo hi>x
REDIR fd 1 mode 0x601 [x
]
  EXEC [echo hi>x
] [hi>x
]
$ echo hi>x
exec echo hi>x
 failed
```

Without the zeros, every word runs on to the end of the line, newline included, so each bracket closes on the line after the word. Running the command shows the damage: the shell creates a file whose name is `x` followed by a newline, and then fails to find a program named after the rest of the line.

<Quiz id="q8" />

The tree is ready, but nothing has run yet. [The next chapter](/xv6-shell-running-commands) follows `runcmd()` through this tree, from the list at the root down to the `exec()` of each program, and shows how the descriptors of a redirection and a pipe are put in place.
