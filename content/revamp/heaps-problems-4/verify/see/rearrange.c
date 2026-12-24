#include <stdio.h>

struct letter {
    char ch;
    int left;      /* copies still to place */
};

/* 1 if x comes out of the heap before y: more copies
   left, or the same number and the smaller letter */
static int before(const struct letter *x,
                  const struct letter *y)
{
    if (x->left != y->left)
        return x->left > y->left;
    return x->ch < y->ch;
}

static void swap(struct letter *x, struct letter *y)
{
    struct letter t = *x;
    *x = *y;
    *y = t;
}

/* max-heap by before: the root has most left */
static void sift_up(struct letter h[], int i)
{
    int p;

    while (i > 0) {
        p = (i - 1) / 2;
        if (!before(&h[i], &h[p]))
            break;
        swap(&h[i], &h[p]);
        i = p;
    }
}

static void sift_down(struct letter h[], int n,
                      int i)
{
    int c;

    while (2 * i + 1 < n) {
        c = 2 * i + 1;
        if (c + 1 < n && before(&h[c + 1], &h[c]))
            c++;
        if (!before(&h[c], &h[i]))
            break;
        swap(&h[i], &h[c]);
        i = c;
    }
}

/* write the letters of s into out so that no 2
   neighbours are equal: 1 if done, 0 if impossible
   (out is then the empty string) */
int rearrange(const char *s, char out[])
{
    struct letter h[26], cur, prev;
    int count[26], size = 0, pos = 0, c;

    for (c = 0; c < 26; c++)
        count[c] = 0;
    for (pos = 0; s[pos] != '\0'; pos++)
        count[s[pos] - 'a']++;
    for (c = 0; c < 26; c++)
        if (count[c] > 0) {
            h[size].ch = (char)('a' + c);
            h[size].left = count[c];
            sift_up(h, size);
            size++;
        }
    prev.ch = '-';
    prev.left = 0;
    pos = 0;
    while (size > 0) {
        cur = h[0];
        h[0] = h[size - 1];
        size--;
        sift_down(h, size, 0);
        out[pos++] = cur.ch;
        cur.left--;
        if (prev.left > 0) {
            h[size] = prev;
            sift_up(h, size);
            size++;
        }
        prev = cur;
    }
    out[pos] = '\0';
    if (prev.left > 0) {
        out[0] = '\0';
        return 0;
    }
    return 1;
}

int main(void)
{
    static const char *tests[] = {"banana", "aaab", "aab", "a"};
    char out[64];
    int t;

    for (t = 0; t < 4; t++) {
        if (rearrange(tests[t], out))
            printf("%s -> %s\n", tests[t], out);
        else
            printf("%s -> impossible\n", tests[t]);
    }
    return 0;
}
