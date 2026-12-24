#include <stdio.h>

struct node {
    int val;
    struct node *next;
};

/* Min-heap of node pointers, ordered by val:
   the root h[0] is the smallest head. */
void sift_up(struct node *h[], int i)
{
    int p;
    struct node *t;
    while (i > 0) {
        p = (i - 1) / 2;
        if (h[p]->val <= h[i]->val)
            break;
        t = h[p];
        h[p] = h[i];
        h[i] = t;
        i = p;
    }
}

void sift_down(struct node *h[], int n, int i)
{
    int c;
    struct node *t;
    for (;;) {
        c = 2 * i + 1;
        if (c >= n)
            break;
        if (c + 1 < n &&
            h[c + 1]->val < h[c]->val)
            c++;
        if (h[i]->val <= h[c]->val)
            break;
        t = h[i];
        h[i] = h[c];
        h[c] = t;
        i = c;
    }
}

/* Merges the k sorted lists into one sorted
   list, re-linking the same nodes.
   h is a work array with room for k pointers. */
struct node *merge_k(struct node *lists[],
                     int k, struct node *h[])
{
    struct node head, *tail = &head, *x;
    int m = 0, i;
    head.next = NULL;
    for (i = 0; i < k; i++) {
        if (lists[i] != NULL) {
            h[m] = lists[i];
            sift_up(h, m);
            m++;
        }
    }
    while (m > 0) {
        x = h[0];
        tail->next = x;
        tail = x;
        if (x->next != NULL) {
            h[0] = x->next;
        } else {
            m--;
            h[0] = h[m];
        }
        sift_down(h, m, 0);
    }
    tail->next = NULL;
    return head.next;
}

/* builds a list of the n values in v, using the
   nodes pool[0..n-1] */
struct node *build(const int v[], int n,
                   struct node pool[])
{
    int i;
    for (i = 0; i < n; i++) {
        pool[i].val = v[i];
        pool[i].next = i + 1 < n ?
                       &pool[i + 1] : NULL;
    }
    return n > 0 ? &pool[0] : NULL;
}

int main(void)
{
    int v0[] = {1, 4, 9}, v1[] = {2, 6}, v2[] = {3, 5, 7, 8};
    struct node pool[9], *lists[3], *h[3], *res, *p;
    lists[0] = build(v0, 3, pool);
    lists[1] = build(v1, 2, pool + 3);
    lists[2] = build(v2, 4, pool + 5);
    res = merge_k(lists, 3, h);
    printf("merged:");
    for (p = res; p != NULL; p = p->next)
        printf(" %d", p->val);
    printf("\n");
    return 0;
}
