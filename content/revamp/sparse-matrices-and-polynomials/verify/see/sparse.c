#include <limits.h>
#include <stdio.h>

#define MAXT 32                  /* room for 32 triplets */
#define MAXC 16                  /* fast_transpose handles up to 16 columns */
#define ROWS 4
#define COLS 5

struct triple { int row, col, val; };
struct sparse { int rows, cols, terms; struct triple t[MAXT]; };

/* keep the non-zero elements of m, in row-major order */
void to_triples(int m[ROWS][COLS], struct sparse *s)
{
    int i, j;
    s->rows = ROWS;
    s->cols = COLS;
    s->terms = 0;
    for (i = 0; i < ROWS; i++)
        for (j = 0; j < COLS; j++)
            if (m[i][j] != 0) {
                s->t[s->terms].row = i;
                s->t[s->terms].col = j;
                s->t[s->terms].val = m[i][j];
                s->terms++;
            }
}

void simple_transpose(const struct sparse *a, struct sparse *b)
{
    int c, i, k = 0;
    b->rows = a->cols; b->cols = a->rows; b->terms = a->terms;
    for (c = 0; c < a->cols; c++)            /* one pass per column of a */
        for (i = 0; i < a->terms; i++)
            if (a->t[i].col == c) {
                b->t[k].row = c;
                b->t[k].col = a->t[i].row;
                b->t[k].val = a->t[i].val;
                k++;
            }
}

void fast_transpose(const struct sparse *a, struct sparse *b)
{
    int count[MAXC], start[MAXC];
    int c, i, k;
    b->rows = a->cols; b->cols = a->rows; b->terms = a->terms;
    for (c = 0; c < MAXC; c++)
        count[c] = 0;
    for (i = 0; i < a->terms; i++)           /* terms in each column of a */
        count[a->t[i].col]++;
    start[0] = 0;
    for (c = 1; c < a->cols; c++)            /* first slot of each column's run */
        start[c] = start[c - 1] + count[c - 1];
    for (i = 0; i < a->terms; i++) {         /* place each term, in row order */
        c = a->t[i].col;
        k = start[c]++;
        b->t[k].row = c;
        b->t[k].col = a->t[i].row;
        b->t[k].val = a->t[i].val;
    }
}

/* s = a + b; returns 0 if the shapes differ or the sum has too many terms */
int add(const struct sparse *a, const struct sparse *b, struct sparse *s)
{
    int i = 0, j = 0, n = a->cols, ka, kb;
    struct triple x;
    if (a->rows != b->rows || a->cols != b->cols) return 0;
    s->rows = a->rows; s->cols = a->cols; s->terms = 0;
    while (i < a->terms || j < b->terms) {
        ka = i < a->terms ? a->t[i].row * n + a->t[i].col : INT_MAX;
        kb = j < b->terms ? b->t[j].row * n + b->t[j].col : INT_MAX;
        if (ka < kb) x = a->t[i++];
        else if (kb < ka) x = b->t[j++];
        else { x = a->t[i++]; x.val += b->t[j++].val; }
        if (x.val == 0) continue;            /* a sum of 0 is not stored */
        if (s->terms == MAXT) return 0;
        s->t[s->terms++] = x;
    }
    return 1;
}

void print(const char *name, const struct sparse *s)
{
    int i;
    printf("%-6s %d x %d:", name, s->rows, s->cols);
    for (i = 0; i < s->terms; i++)
        printf(" (%d,%d,%d)", s->t[i].row, s->t[i].col, s->t[i].val);
    printf("\n");
}

void set(struct sparse *s, int rows, int cols, int n, const int t[][3])
{
    int i;
    s->rows = rows; s->cols = cols; s->terms = n;
    for (i = 0; i < n; i++) {
        s->t[i].row = t[i][0];
        s->t[i].col = t[i][1];
        s->t[i].val = t[i][2];
    }
}

static const int TB[3][3] = {{0, 1, 3}, {1, 2, 5}, {2, 0, 7}};
static const int TC[3][3] = {{0, 1, 4}, {1, 2, -5}, {2, 1, 2}};

int main(void)
{
    int m[ROWS][COLS] = {{0, 0, 1, 0, 2},
                         {4, 0, 0, 0, 0},
                         {3, 0, 0, 1, 0},
                         {0, 0, 0, 9, 6}};
    static struct sparse a, s, f, b, c, sum;
    to_triples(m, &a);
    print("A", &a);
    simple_transpose(&a, &s);
    print("simple", &s);
    fast_transpose(&a, &f);
    print("fast", &f);

    set(&b, 3, 3, 3, TB);
    set(&c, 3, 3, 3, TC);
    print("B", &b);
    print("C", &c);
    if (add(&b, &c, &sum))
        print("B + C", &sum);
    if (!add(&a, &f, &sum))
        printf("A + fast: the shapes differ, no sum\n");
    return 0;
}
