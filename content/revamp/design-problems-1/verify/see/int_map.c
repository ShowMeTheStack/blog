#include <stdio.h>
#include <stdlib.h>

#define EMPTY -1          /* never held a key */
#define GONE -2           /* a tombstone */

/* Open addressing with linear probing:
   every key lives in the array itself.
   Keys and values are 0 or more. */
typedef struct {
    int M, n;             /* slots, live keys */
    int *key, *val;
} Map;

void map_init(Map *h, int M)
{
    int i;
    h->M = M;
    h->n = 0;
    h->key = (int *)malloc(M * sizeof(int));
    h->val = (int *)malloc(M * sizeof(int));
    if (h->key == NULL || h->val == NULL)
        exit(1);
    for (i = 0; i < M; i++)
        h->key[i] = EMPTY;
}

/* the slot holding key, or -1 */
static int find(const Map *h, int key)
{
    int i, s = key % h->M;
    for (i = 0; i < h->M; i++) {
        if (h->key[s] == EMPTY)
            return -1;      /* the run ended */
        if (h->key[s] == key)
            return s;
        s = (s + 1) % h->M; /* next slot */
    }
    return -1;
}

int map_get(const Map *h, int key)
{
    int s = find(h, key);
    return s < 0 ? -1 : h->val[s];
}

void map_put(Map *h, int key, int val)
{
    int i, s = key % h->M, tomb = -1;
    for (i = 0; i < h->M; i++) {
        if (h->key[s] == key) {
            h->val[s] = val;    /* update */
            return;
        }
        if (h->key[s] == EMPTY)
            break;              /* key is new */
        if (h->key[s] == GONE && tomb < 0)
            tomb = s;           /* remember it */
        s = (s + 1) % h->M;
    }
    if (tomb >= 0)
        s = tomb;               /* reuse */
    else if (i == h->M)
        exit(1);                /* table full */
    h->key[s] = key;
    h->val[s] = val;
    h->n++;
}

void map_remove(Map *h, int key)
{
    int s = find(h, key);
    if (s >= 0) {
        h->key[s] = GONE;       /* not EMPTY */
        h->n--;
    }
}

void map_free(Map *h)
{
    free(h->key);
    free(h->val);
}

int main(void)
{
    Map h;
    map_init(&h, 11);
    map_put(&h, 5, 50);
    map_put(&h, 16, 160);
    map_put(&h, 27, 270);
    printf("get 16 -> %d\n", map_get(&h, 16));
    map_remove(&h, 16);
    printf("get 27 -> %d\n", map_get(&h, 27));
    map_put(&h, 38, 380);
    printf("get 38 -> %d\n", map_get(&h, 38));
    printf("get 16 -> %d\n", map_get(&h, 16));
    map_put(&h, 5, 55);
    printf("get 5 -> %d\n", map_get(&h, 5));
    map_remove(&h, 99);
    printf("%d keys\n", h.n);
    map_free(&h);
    return 0;
}
