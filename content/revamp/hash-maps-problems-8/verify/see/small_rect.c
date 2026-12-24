#include <stdio.h>

#define M 2053    /* table size, prime; n <= 500 */
#define W 40001   /* coordinates are 0..40000 */
static int key[M], used[M];

/* the slot of point (x, y), or the empty slot for it */
static int find(int x, int y)
{
    int k = x * W + y;
    int h = (int)((unsigned)k % M);
    while (used[h] && key[h] != k)
        h = (h + 1) % M;
    return h;
}

/* n distinct points (x[i], y[i]). Returns the smallest
   area of a rectangle with sides along the axes whose 4
   corners are given points, or 0 when there is none. */
int small_rect(const int x[], const int y[], int n)
{
    int i, j, h, best = 0, area;
    for (h = 0; h < M; h++)
        used[h] = 0;
    for (i = 0; i < n; i++) {
        h = find(x[i], y[i]);
        used[h] = 1;
        key[h] = x[i] * W + y[i];
    }
    for (i = 0; i < n; i++)
        for (j = 0; j < n; j++) {
            if (x[i] >= x[j] || y[i] >= y[j])
                continue;     /* i must be lower left */
            if (!used[find(x[i], y[j])])
                continue;     /* no upper left corner */
            if (!used[find(x[j], y[i])])
                continue;     /* no lower right corner */
            area = (x[j] - x[i]) * (y[j] - y[i]);
            if (best == 0 || area < best)
                best = area;
        }
    return best;
}

int main(void)
{
    int x[] = {1, 1, 3, 3, 2, 4, 4};
    int y[] = {1, 3, 1, 3, 2, 1, 3};
    printf("smallest area %d\n", small_rect(x, y, 7));
    return 0;
}
