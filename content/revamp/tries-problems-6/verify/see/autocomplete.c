#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ALPHA 27    /* 'a' to 'z', then the space */
#define MAXS 64     /* sentence length limit */
#define TOP 3       /* completions per keystroke */

struct node {
    struct node *next[ALPHA];
    int count;      /* 0: no sentence ends here */
};

/* the search box: the history and what is typed */
struct box {
    struct node *root;
    struct node *cur;   /* node of the typed text */
    char typed[MAXS];
    int len;
};

static int slot(char ch)
{
    return ch == ' ' ? 26 : ch - 'a';
}

static char letter(int c)
{
    return c == 26 ? ' ' : (char)('a' + c);
}

static struct node *node_new(void)
{
    struct node *t = malloc(sizeof *t);
    int c;

    if (t == NULL)
        exit(1);
    for (c = 0; c < ALPHA; c++)
        t->next[c] = NULL;
    t->count = 0;
    return t;
}

static void trie_free(struct node *t)
{
    int c;

    if (t == NULL)
        return;
    for (c = 0; c < ALPHA; c++)
        trie_free(t->next[c]);
    free(t);
}

/* the sentence s was searched times more */
static void history_add(struct node *root,
                        const char *s, int times)
{
    struct node *cur = root;
    int i, c;

    for (i = 0; s[i] != '\0'; i++) {
        c = slot(s[i]);
        if (cur->next[c] == NULL)
            cur->next[c] = node_new();
        cur = cur->next[c];
    }
    cur->count += times;
}

/* 1 if (cnt, s) ranks before (cnt2, s2):
   more searches first, then a to z */
static int before(int cnt, const char *s,
                  int cnt2, const char *s2)
{
    if (cnt != cnt2)
        return cnt > cnt2;
    return strcmp(s, s2) < 0;
}

/* offer one sentence to the sorted list of TOP */
static void offer(const char *s, int cnt,
                  char top[][MAXS], int tc[], int *k)
{
    int p = *k;

    if (p == TOP) {
        p--;
        if (!before(cnt, s, tc[p], top[p]))
            return;
    } else
        (*k)++;
    while (p > 0
        && before(cnt, s, tc[p - 1], top[p - 1])) {
        strcpy(top[p], top[p - 1]);
        tc[p] = tc[p - 1];
        p--;
    }
    strcpy(top[p], s);
    tc[p] = cnt;
}

/* offer every sentence below t; buf[0..depth-1]
   holds the letters of the path */
static void collect(const struct node *t, char *buf,
                    int depth, char top[][MAXS],
                    int tc[], int *k)
{
    int c;

    if (t->count > 0) {
        buf[depth] = '\0';
        offer(buf, t->count, top, tc, k);
    }
    for (c = 0; c < ALPHA; c++)
        if (t->next[c] != NULL) {
            buf[depth] = letter(c);
            collect(t->next[c], buf, depth + 1,
                    top, tc, k);
        }
}

/* the history: n sentences with their counts */
void box_init(struct box *b, const char *sent[],
              const int times[], int n)
{
    int i;

    b->root = node_new();
    for (i = 0; i < n; i++)
        history_add(b->root, sent[i], times[i]);
    b->cur = b->root;
    b->len = 0;
}

void box_free(struct box *b)
{
    trie_free(b->root);
    b->root = b->cur = NULL;
}

/* one typed character; the completions go to out
   with their counts in cnt; returns how many */
int box_input(struct box *b, char ch,
              char out[][MAXS], int cnt[])
{
    char buf[MAXS];
    int k = 0;

    if (ch == '#') {
        if (b->len > 0) {
            b->typed[b->len] = '\0';
            history_add(b->root, b->typed, 1);
        }
        b->len = 0;
        b->cur = b->root;
        return 0;
    }
    if (b->len < MAXS - 1)
        b->typed[b->len++] = ch;
    if (b->cur != NULL)
        b->cur = b->cur->next[slot(ch)];
    if (b->cur == NULL)
        return 0;
    memcpy(buf, b->typed, (size_t)b->len);
    collect(b->cur, buf, b->len, out, cnt, &k);
    return k;
}

int main(void)
{
    const char *hist[] = { "coffee", "chai latte",
                           "chai", "chana masala",
                           "cheese toast" };
    const int times[] = { 5, 4, 3, 2, 2 };
    const char *stream = "chai#ch#";
    struct box b;
    char out[TOP][MAXS];
    int cnt[TOP], i, j, k;

    box_init(&b, hist, times, 5);
    for (i = 0; stream[i] != '\0'; i++) {
        k = box_input(&b, stream[i], out, cnt);
        printf("%c:", stream[i]);
        if (stream[i] == '#')
            printf(" (sentence saved)");
        else if (k == 0)
            printf(" (nothing)");
        for (j = 0; j < k; j++)
            printf("%s \"%s\" %d", j ? "," : "",
                   out[j], cnt[j]);
        printf("\n");
    }
    box_free(&b);
    return 0;
}
