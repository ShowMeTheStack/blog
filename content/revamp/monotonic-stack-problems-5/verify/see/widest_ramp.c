#include <stdio.h>

#define MAXN 100

/* A ramp is a pair of positions i < j with a[i] <= a[j];
   its width is j - i. Returns the width of the widest
   ramp, or 0 when there is none.
   Pass 1 keeps the candidate left ends on a stack: the
   positions whose value is smaller than every value
   before them (bottom to top the values fall).
   Pass 2 walks j from the right end: every left end on
   the stack that pairs with this j is popped, because
   this j is the farthest right end it will ever get. */
int widest_ramp(const int a[], int n)
{
    int st[MAXN];
    int top = 0, i, j, best = 0;
    for (i = 0; i < n; i++)
        if (top == 0 || a[i] < a[st[top - 1]])
            st[top++] = i;
    for (j = n - 1; j >= 0 && top > 0; j--)
        while (top > 0 && a[st[top - 1]] <= a[j]) {
            int w = j - st[--top];
            if (w > best)
                best = w;
        }
    return best;
}

int main(void)
{
    int a[] = {7, 2, 9, 3, 1, 8, 4, 6};
    printf("widest ramp: %d\n", widest_ramp(a, 8));
    return 0;
}
