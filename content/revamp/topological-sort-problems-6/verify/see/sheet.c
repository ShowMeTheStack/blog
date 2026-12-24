/* sheet.c: a small spreadsheet whose formula cells are recomputed in topological order. */
#include <stdio.h>

#define MAXR 26
#define MAXC 26
#define MAXCELL (MAXR * MAXC)

static int rows, cols;                 /* the sheet is rows x cols, cell id = (r - 1) * cols + (c - 'A') */
static int value[MAXCELL];             /* the number the cell shows */
static int uses[MAXCELL][MAXCELL];     /* uses[d][s] = how many times d's formula counts cell s */

static int cell_id(int r, char c)
{
    return (r - 1) * cols + (c - 'A');
}

void sheet_init(int r, char lastcol)
{
    int d, s;
    rows = r;
    cols = lastcol - 'A' + 1;
    for (d = 0; d < rows * cols; d++) {
        value[d] = 0;
        for (s = 0; s < rows * cols; s++)
            uses[d][s] = 0;
    }
}

static const char *number(const char *p, int *out)
{
    *out = 0;                          /* the digits at p, as a number */
    while (*p >= '0' && *p <= '9')
        *out = *out * 10 + (*p++ - '0');
    return p;
}

/* "B3" names one cell, "A1:C2" every cell of that block: each is counted once more in d */
static void add_refs(int d, const char *ref)
{
    int r1, r2, c1, c2, r, c;
    c1 = ref[0] - 'A';
    ref = number(ref + 1, &r1);
    c2 = c1;
    r2 = r1;
    if (*ref == ':') {
        c2 = ref[1] - 'A';
        number(ref + 2, &r2);
    }
    for (r = r1; r <= r2; r++)
        for (c = c1; c <= c2; c++)
            uses[d][(r - 1) * cols + c]++;
}

static int evaluate(int d)             /* d's formula, from the values the cells hold now */
{
    int s, total = 0;
    for (s = 0; s < rows * cols; s++)
        total += uses[d][s] * value[s];
    return total;
}

/* Cell x has a new value. Every cell downstream of x is recomputed once, in an order
   where all of its inputs are already final: Kahn's algorithm on those cells. */
static void propagate(int x)
{
    int reach[MAXCELL], indeg[MAXCELL];
    int queue[MAXCELL];
    int front = 0, rear = 0, u, d, s;
    for (d = 0; d < rows * cols; d++) {
        reach[d] = 0;
        indeg[d] = 0;
    }
    reach[x] = 1;
    queue[rear++] = x;
    while (front < rear) {                     /* pass 1: which cells can change at all */
        u = queue[front++];
        for (d = 0; d < rows * cols; d++)
            if (uses[d][u] && !reach[d]) {
                reach[d] = 1;
                queue[rear++] = d;
            }
    }
    for (d = 0; d < rows * cols; d++)          /* pass 2: in-degree inside that set only */
        if (reach[d] && d != x)
            for (s = 0; s < rows * cols; s++)
                if (reach[s] && uses[d][s])
                    indeg[d]++;
    front = rear = 0;
    queue[rear++] = x;
    while (front < rear) {                     /* pass 3: Kahn, recompute a cell when it is popped */
        u = queue[front++];
        if (u != x)
            value[u] = evaluate(u);
        for (d = 0; d < rows * cols; d++)
            if (uses[d][u] && --indeg[d] == 0)
                queue[rear++] = d;
    }
}

void sheet_put(int r, char c, int v)   /* a plain number: any old formula is dropped */
{
    int d = cell_id(r, c), s;
    for (s = 0; s < rows * cols; s++)
        uses[d][s] = 0;
    value[d] = v;
    propagate(d);
}

/* the cell becomes the sum of the k references and the sum is returned */
int sheet_total(int r, char c,
                const char *refs[], int k)
{
    int d = cell_id(r, c), s, i;
    for (s = 0; s < rows * cols; s++)
        uses[d][s] = 0;
    for (i = 0; i < k; i++)
        add_refs(d, refs[i]);
    value[d] = evaluate(d);
    propagate(d);
    return value[d];
}

int sheet_get(int r, char c)
{
    return value[cell_id(r, c)];
}

int main(void)
{
    const char *f1[] = {"A1", "B1"};
    const char *f2[] = {"A1:B1", "A2"};
    const char *f3[] = {"A2", "B2", "A2"};
    sheet_init(3, 'C');
    sheet_put(1, 'A', 2);
    sheet_put(1, 'B', 3);
    printf("A2 = A1 + B1: %d\n", sheet_total(2, 'A', f1, 2));
    printf("B2 = A1:B1 + A2: %d\n", sheet_total(2, 'B', f2, 2));
    printf("A3 = A2 + B2 + A2: %d\n", sheet_total(3, 'A', f3, 3));
    sheet_put(1, 'A', 7);
    printf("A1 = 7 now: A2 %d, B2 %d, A3 %d\n", sheet_get(2, 'A'), sheet_get(2, 'B'), sheet_get(3, 'A'));
    return 0;
}
