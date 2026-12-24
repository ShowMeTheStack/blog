#include <stdio.h>
#include <stdlib.h>

/* A row of n distinct numbers is lost; only its
   n - 1 neighbour pairs are left, shuffled, each
   pair in either order. rebuild_row writes one
   valid row into out[] (the reverse is valid too).
   A hash map from a number to its 1 or 2
   neighbours: open addressing with linear
   probing, M = 2 n + 1 slots; cnt 0 = empty. */
typedef struct {
    int key, cnt, nb[2];
} Slot;

/* the slot of key, or the empty slot where
   it belongs (C: -3 % 11 is -3, so fix it) */
static int slot_of(const Slot t[], int M, int key)
{
    int s = key % M;
    if (s < 0)
        s += M;
    while (t[s].cnt > 0 && t[s].key != key)
        s = (s + 1) % M;
    return s;
}

static void add_nb(Slot t[], int M, int a, int b)
{
    int s = slot_of(t, M, a);
    t[s].key = a;
    t[s].nb[t[s].cnt] = b;
    t[s].cnt++;
}

void rebuild_row(int pairs[][2], int n, int out[])
{
    int M = 2 * n + 1, i, s, prev, cur;
    Slot *t;
    t = (Slot *)calloc((size_t)M, sizeof(Slot));
    if (t == NULL)
        exit(1);
    for (i = 0; i < n - 1; i++) {
        add_nb(t, M, pairs[i][0], pairs[i][1]);
        add_nb(t, M, pairs[i][1], pairs[i][0]);
    }
    s = 0;          /* an end has 1 neighbour */
    while (t[s].cnt != 1)
        s++;
    cur = t[s].key;
    out[0] = cur;
    prev = cur;         /* nothing before the end */
    for (i = 1; i < n; i++) {
        int nx;
        s = slot_of(t, M, cur);
        nx = t[s].nb[0];
        if (nx == prev)     /* do not walk back */
            nx = t[s].nb[1];
        prev = cur;
        cur = nx;
        out[i] = cur;
    }
    free(t);
}

int main(void)
{
    int pairs[][2] = {{4, -2}, {1, 4}, {-3, 1}, {-2, 7}};
    int out[5], i;
    rebuild_row(pairs, 5, out);
    for (i = 0; i < 5; i++)
        printf(i ? " %d" : "%d", out[i]);
    printf("\n");
    return 0;
}
