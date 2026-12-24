#include <stdio.h>
#include <string.h>

#define MAXW 64     /* distinct words at most */
#define TAB 128     /* hash slots, over 2 * MAXW */

struct entry {
    const char *word;
    int count;
};

/* 1 if a leaves the heap before b: fewer uses,
   or the same count and later in the alphabet */
static int weaker(const struct entry *a,
                  const struct entry *b)
{
    if (a->count != b->count)
        return a->count < b->count;
    return strcmp(a->word, b->word) > 0;
}

static void swap(struct entry *x, struct entry *y)
{
    struct entry t = *x;
    *x = *y;
    *y = t;
}

/* min-heap by weaker: the root is the weakest */
static void sift_up(struct entry h[], int i)
{
    int p;

    while (i > 0) {
        p = (i - 1) / 2;
        if (!weaker(&h[i], &h[p]))
            break;
        swap(&h[i], &h[p]);
        i = p;
    }
}

static void sift_down(struct entry h[], int n, int i)
{
    int c;

    while (2 * i + 1 < n) {
        c = 2 * i + 1;
        if (c + 1 < n && weaker(&h[c + 1], &h[c]))
            c++;
        if (!weaker(&h[c], &h[i]))
            break;
        swap(&h[i], &h[c]);
        i = c;
    }
}

static unsigned hash(const char *w)
{
    unsigned h = 5381;

    while (*w != '\0')
        h = h * 33 + (unsigned)*w++;
    return h % TAB;
}

/* count the words: ent[] gets one entry per
   distinct word, in order of first appearance;
   returns how many */
static int count_words(const char *words[], int n,
                       struct entry ent[])
{
    int slot[TAB];      /* index in ent, or -1 */
    int i, m = 0;
    unsigned s;

    for (s = 0; s < TAB; s++)
        slot[s] = -1;
    for (i = 0; i < n; i++) {
        s = hash(words[i]);
        while (slot[s] != -1 &&
               strcmp(words[i], ent[slot[s]].word))
            s = (s + 1) % TAB;
        if (slot[s] == -1) {
            slot[s] = m;
            ent[m].word = words[i];
            ent[m].count = 0;
            m++;
        }
        ent[slot[s]].count++;
    }
    return m;
}

/* the k most used words, most used first, ties
   in alphabetical order; returns how many */
int top_words(const char *words[], int n, int k,
              const char *out[])
{
    struct entry ent[MAXW], heap[MAXW];
    int m, i, size = 0, got;

    if (k < 1)
        return 0;
    m = count_words(words, n, ent);
    for (i = 0; i < m; i++) {
        if (size < k) {
            heap[size] = ent[i];
            sift_up(heap, size);
            size++;
        } else if (weaker(&heap[0], &ent[i])) {
            heap[0] = ent[i];
            sift_down(heap, size, 0);
        }
    }
    got = size;
    for (i = got - 1; i >= 0; i--) {
        out[i] = heap[0].word;
        heap[0] = heap[size - 1];
        size--;
        sift_down(heap, size, 0);
    }
    return got;
}

int main(void)
{
    const char *words[] = {"fig", "kiwi", "mango", "apple",
                           "kiwi", "mango", "kiwi", "apple",
                           "date", "mango", "apple", "fig"};
    const char *out[MAXW];
    struct entry ent[MAXW];
    int n = 12, m, got, i, k;

    for (k = 2; k <= 5; k += 3) {
        got = top_words(words, n, k, out);
        printf("k = %d:", k);
        for (i = 0; i < got; i++)
            printf(" %s", out[i]);
        printf("\n");
    }
    m = count_words(words, n, ent);
    printf("counts:");
    for (i = 0; i < m; i++)
        printf(" %s %d", ent[i].word, ent[i].count);
    printf("\n");
    return 0;
}
