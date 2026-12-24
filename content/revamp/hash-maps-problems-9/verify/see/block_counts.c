#include <stdio.h>

#define M 65521   /* table size, prime; at most 4 * 10000 blocks */
static int krow[M], kcol[M], used[M], cnt[M];

/* the slot of block (r, c), or the empty slot for it */
static int find(int r, int c)
{
    unsigned h = ((unsigned)r * 1000003u + (unsigned)c) % M;
    while (used[h] && (krow[h] != r || kcol[h] != c))
        h = (h + 1) % M;
    return (int)h;
}

/* A grid of m rows and n columns; the k marked cells
   are (r[i], c[i]), all different. A block is a 2 by 2
   square of cells; its top left cell names it. Fills
   out[j] = number of blocks that hold exactly j marked
   cells, j = 0..4. */
void block_counts(int m, int n, const int r[],
                  const int c[], int k, long out[5])
{
    int i, j, br, bc, h;
    for (h = 0; h < M; h++)
        used[h] = 0;
    for (j = 0; j < 5; j++)
        out[j] = 0;
    for (i = 0; i < k; i++)
        for (br = r[i] - 1; br <= r[i]; br++)
            for (bc = c[i] - 1; bc <= c[i]; bc++) {
                if (br < 0 || bc < 0 ||
                    br > m - 2 || bc > n - 2)
                    continue;
                h = find(br, bc);
                if (!used[h]) {
                    used[h] = 1;
                    krow[h] = br;
                    kcol[h] = bc;
                    cnt[h] = 0;
                }
                cnt[h]++;
            }
    for (h = 0; h < M; h++)
        if (used[h])
            out[cnt[h]]++;
    out[0] = (long)(m - 1) * (n - 1)
             - out[1] - out[2] - out[3] - out[4];
}

int main(void)
{
    int r[] = {0, 1, 1, 3}, c[] = {0, 1, 2, 3};
    long out[5];
    int j;
    block_counts(4, 4, r, c, 4, out);
    for (j = 0; j < 5; j++)
        printf("%d marked: %ld block(s)\n", j, out[j]);
    return 0;
}
