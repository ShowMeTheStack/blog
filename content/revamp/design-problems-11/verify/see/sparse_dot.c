#include <stdio.h>
#include <stdlib.h>

/* A sparse vector keeps only its non-zero
   entries: the position and the value, in
   increasing position order. */
typedef struct {
    int n;        /* length of the vector */
    int k;        /* how many non-zeros */
    int *pos;     /* pos[0..k-1], increasing */
    int *val;     /* val[i] sits at pos[i] */
} SVec;

/* room for k ints (k + 1 so that k = 0
   still gets a block) */
static int *ints(int k)
{
    int *p;
    p = (int *)malloc((k + 1) * sizeof *p);
    if (p == NULL) exit(1);
    return p;
}

void svec_build(SVec *s, const int a[],
                int n)
{
    int i, k = 0;
    for (i = 0; i < n; i++)
        if (a[i] != 0)
            k++;
    s->n = n;
    s->k = k;
    s->pos = ints(k);
    s->val = ints(k);
    k = 0;
    for (i = 0; i < n; i++)
        if (a[i] != 0) {
            s->pos[k] = i;
            s->val[k] = a[i];
            k++;
        }
}

/* Only a position where BOTH are non-zero
   adds to the sum: walk the two sorted
   position lists together. */
int svec_dot(const SVec *x, const SVec *y)
{
    int i = 0, j = 0, sum = 0;
    while (i < x->k && j < y->k) {
        if (x->pos[i] < y->pos[j])
            i++;
        else if (x->pos[i] > y->pos[j])
            j++;
        else {
            sum += x->val[i] * y->val[j];
            i++;
            j++;
        }
    }
    return sum;
}

void svec_free(SVec *s)
{
    free(s->pos);
    free(s->val);
}

static void svec_print(const char *name,
                       const SVec *s)
{
    int i;
    printf("%s:", name);
    for (i = 0; i < s->k; i++)
        printf(" (%d,%d)", s->pos[i], s->val[i]);
    printf("\n");
}

int main(void)
{
    int a[8] = {0, 3, 0, 0, 5, 0, 2, 0};
    int b[8] = {4, 0, 0, 7, 1, 0, 6, 0};
    SVec x, y;
    svec_build(&x, a, 8);
    svec_build(&y, b, 8);
    svec_print("a", &x);
    svec_print("b", &y);
    printf("dot = %d\n", svec_dot(&x, &y));
    svec_free(&x);
    svec_free(&y);
    return 0;
}
