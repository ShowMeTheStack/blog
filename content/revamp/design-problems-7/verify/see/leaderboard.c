#include <stdio.h>
#include <stdlib.h>

/* A leaderboard: add(id, points) adds points to a
   player (a new player starts at 0), top(K) is the
   sum of the K highest scores, reset(id) takes the
   player off the board. Player ids are 1 or more
   and points are 1 or more, so score 0 means "not
   on the board". Hash map id -> score with linear
   probing (id 0 marks an empty slot), and a min
   heap of size K for top(K). */
typedef struct {
    int M;          /* slots, prime > 2 * players */
    int *id, *score;
} Board;

void board_init(Board *b, int M)
{
    int i;
    b->M = M;
    b->id = (int *)malloc(M * sizeof(int));
    b->score = (int *)malloc(M * sizeof(int));
    if (b->id == NULL || b->score == NULL)
        exit(1);
    for (i = 0; i < M; i++)
        b->id[i] = b->score[i] = 0;
}

/* the slot of id, or the empty slot for it */
static int slot_of(const Board *b, int id)
{
    int s = id % b->M;
    while (b->id[s] != 0 && b->id[s] != id)
        s = (s + 1) % b->M;
    return s;
}

void board_add(Board *b, int id, int points)
{
    int s = slot_of(b, id);
    if (b->id[s] == 0) {        /* a new player */
        b->id[s] = id;
        b->score[s] = 0;
    }
    b->score[s] += points;
}

void board_reset(Board *b, int id)
{
    int s = slot_of(b, id);
    if (b->id[s] == id)
        b->score[s] = 0;        /* off the board */
}

/* min heap of the K best scores seen so far */
static void sift_down(int h[], int k, int i)
{
    for (;;) {
        int l = 2 * i + 1, r = l + 1, m = i, t;
        if (l < k && h[l] < h[m]) m = l;
        if (r < k && h[r] < h[m]) m = r;
        if (m == i) return;
        t = h[i]; h[i] = h[m]; h[m] = t;
        i = m;
    }
}

int board_top(const Board *b, int K)
{
    int *h = (int *)malloc(K * sizeof(int));
    int s, k = 0, sum = 0;
    if (h == NULL)
        exit(1);
    for (s = 0; s < b->M; s++) {
        int sc;
        if (b->id[s] == 0)
            continue;           /* empty slot */
        sc = b->score[s];
        if (sc == 0)
            continue;       /* reset, off board */
        if (k < K) {        /* heap not full yet */
            int i = k++;
            h[i] = sc;
            while (i > 0 && h[(i - 1) / 2] > h[i]) {
                int t = h[i];
                h[i] = h[(i - 1) / 2];
                h[(i - 1) / 2] = t;
                i = (i - 1) / 2;
            }
        } else if (sc > h[0]) { /* beats the K-th */
            h[0] = sc;
            sift_down(h, K, 0);
        }
    }
    for (s = 0; s < k; s++)
        sum += h[s];
    free(h);
    return sum;
}

void board_free(Board *b)
{
    free(b->id);
    free(b->score);
}

int main(void)
{
    Board b;
    board_init(&b, 11);
    board_add(&b, 7, 40);
    board_add(&b, 3, 25);
    board_add(&b, 12, 60);
    board_add(&b, 14, 25);
    printf("top 2 -> %d\n", board_top(&b, 2));
    board_add(&b, 3, 30);
    printf("top 2 -> %d\n", board_top(&b, 2));
    board_reset(&b, 12);
    printf("top 2 -> %d\n", board_top(&b, 2));
    board_add(&b, 12, 10);
    printf("top 3 -> %d\n", board_top(&b, 3));
    printf("top 1 -> %d\n", board_top(&b, 1));
    board_free(&b);
    return 0;
}
