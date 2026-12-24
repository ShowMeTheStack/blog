/* A stack with push, pop, top, peekmax and popmax, where popmax removes the
   largest value (the one nearest the top if it repeats). Every pushed value
   gets an id. Two views share the ids: a plain stack of ids and a max heap
   of ids ordered by (value, id). A removal only marks the id gone; each view
   drops gone ids from its top when it next looks there (lazy deletion).
   push, popmax: O(log n); pop, top, peekmax: O(log n) amortized. */
#include <stdio.h>
#include <stdlib.h>

typedef struct {
    int *val;        /* val[id]: the value pushed as id */
    int *gone;       /* gone[id]: 1 once removed */
    int *st, sn;     /* ids bottom to top */
    int *heap, hn;   /* max heap of ids */
    int n, cap;      /* ids used, pushes allowed */
} MaxStack;

void ms_init(MaxStack *s, int cap)
{
    s->val = (int *)malloc(cap * sizeof(int));
    s->gone = (int *)malloc(cap * sizeof(int));
    s->st = (int *)malloc(cap * sizeof(int));
    s->heap = (int *)malloc(cap * sizeof(int));
    if (s->val == NULL || s->gone == NULL ||
        s->st == NULL || s->heap == NULL)
        exit(1);
    s->sn = s->hn = s->n = 0;
    s->cap = cap;
}

/* id a beats id b: larger value, or equal and newer */
static int beats(const MaxStack *s, int a, int b)
{
    return s->val[a] > s->val[b] ||
           (s->val[a] == s->val[b] && a > b);
}

static void sift_up(MaxStack *s, int i)
{
    int *h = s->heap, t;
    while (i > 0 && beats(s, h[i], h[(i - 1) / 2])) {
        t = h[i];
        h[i] = h[(i - 1) / 2];
        h[(i - 1) / 2] = t;
        i = (i - 1) / 2;
    }
}

static void sift_down(MaxStack *s, int i)
{
    int *h = s->heap, c, t;
    while (2 * i + 1 < s->hn) {
        c = 2 * i + 1;           /* the bigger child */
        if (c + 1 < s->hn && beats(s, h[c + 1], h[c]))
            c++;
        if (!beats(s, h[c], h[i]))
            break;
        t = h[i];
        h[i] = h[c];
        h[c] = t;
        i = c;
    }
}

/* drop removed ids from the top of each view */
static void clean_stack(MaxStack *s)
{
    while (s->sn > 0 && s->gone[s->st[s->sn - 1]])
        s->sn--;
}

static void clean_heap(MaxStack *s)
{
    while (s->hn > 0 && s->gone[s->heap[0]]) {
        s->heap[0] = s->heap[--s->hn];
        sift_down(s, 0);
    }
}

void ms_push(MaxStack *s, int v)
{
    int id = s->n++;
    if (id == s->cap) exit(1);
    s->val[id] = v;
    s->gone[id] = 0;
    s->st[s->sn++] = id;
    s->heap[s->hn++] = id;
    sift_up(s, s->hn - 1);
}

/* pop, top, peekmax, popmax: the stack must not be empty */
int ms_top(MaxStack *s)
{
    clean_stack(s);
    return s->val[s->st[s->sn - 1]];
}

int ms_pop(MaxStack *s)
{
    int id;
    clean_stack(s);
    id = s->st[--s->sn];
    s->gone[id] = 1;             /* the heap learns later */
    return s->val[id];
}

int ms_peekmax(MaxStack *s)
{
    clean_heap(s);
    return s->val[s->heap[0]];
}

int ms_popmax(MaxStack *s)
{
    int id;
    clean_heap(s);
    id = s->heap[0];
    s->gone[id] = 1;             /* the stack learns later */
    s->heap[0] = s->heap[--s->hn];
    sift_down(s, 0);
    return s->val[id];
}

void ms_free(MaxStack *s)
{
    free(s->val);
    free(s->gone);
    free(s->st);
    free(s->heap);
    s->val = s->gone = s->st = s->heap = NULL;
    s->sn = s->hn = s->n = s->cap = 0;
}

int main(void)
{
    MaxStack s;
    ms_init(&s, 8);
    ms_push(&s, 5);
    ms_push(&s, 1);
    ms_push(&s, 5);
    ms_push(&s, 9);
    ms_push(&s, 2);
    printf("top -> %d\n", ms_top(&s));
    printf("popmax -> %d\n", ms_popmax(&s));
    printf("peekmax -> %d\n", ms_peekmax(&s));
    printf("pop -> %d\n", ms_pop(&s));
    printf("top -> %d\n", ms_top(&s));
    printf("popmax -> %d\n", ms_popmax(&s));
    printf("top -> %d\n", ms_top(&s));
    printf("peekmax -> %d\n", ms_peekmax(&s));
    printf("popmax -> %d\n", ms_popmax(&s));
    printf("top -> %d\n", ms_top(&s));
    printf("pop -> %d\n", ms_pop(&s));
    ms_free(&s);
    return 0;
}
