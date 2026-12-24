#include <stdio.h>

#define M 211  /* table size, prime */
static int key[M], used[M];

/* the slot of x, or the empty slot where x goes */
static int find(int x)
{
    int h = (int)((unsigned)x % M);
    while (used[h] && key[h] != x)
        h = (h + 1) % M;
    return h;
}

/* Length of the longest run x, x+1, x+2 ... of values
   that all occur in a (any order, repeats allowed).
   Needs n <= 100 and |a[i]| <= 10^9. */
int longest_run(const int a[], int n)
{
    int u[100], d = 0, i, h, best = 0;
    for (h = 0; h < M; h++)
        used[h] = 0;
    for (i = 0; i < n; i++) {
        h = find(a[i]);
        if (!used[h]) {
            used[h] = 1;
            key[h] = a[i];
            u[d++] = a[i];     /* once each */
        }
    }
    for (i = 0; i < d; i++) {
        if (!used[find(u[i] - 1)]) { /* a start */
            int x = u[i], len = 1;
            while (used[find(x + 1)]) {
                x++;
                len++;
            }
            if (len > best)
                best = len;
        }
    }
    return best;
}

int main(void)
{
    int a[] = {31, 8, 5, 30, 6, 29, 7, 40, 32, 9, 4};
    printf("longest run %d\n", longest_run(a, 11));
    return 0;
}
