#include <stdio.h>

/* out[w] = the largest of a[w] .. a[w + k - 1],
   for every window w. dq is room for n indices.
   Returns the number of windows, n - k + 1, or 0
   if k < 1 or k > n. */
int window_max(const int a[], int n, int k,
               int dq[], int out[])
{
    /* the deque is dq[front .. back - 1] */
    int front = 0, back = 0;
    int i, w = 0;
    if (k < 1 || k > n)
        return 0;
    for (i = 0; i < n; i++) {
        while (back > front &&
               a[dq[back - 1]] <= a[i])
            /* smaller, older: never wins */
            back--;
        dq[back++] = i;
        if (dq[front] <= i - k)
            /* the front left the window */
            front++;
        if (i >= k - 1)
            /* the front is the maximum */
            out[w++] = a[dq[front]];
    }
    return w;
}

int main(void)
{
    int a[9] = {4, 7, 3, 2, 1, 5, 3, 3, 8};
    int dq[9], out[9];
    int n = 9, k = 3, w, i;
    w = window_max(a, n, k, dq, out);
    for (i = 0; i < w; i++)
        printf("%d ", out[i]);
    printf("\n");
    return 0;
}
