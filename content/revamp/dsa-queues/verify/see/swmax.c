#include <stdio.h>

#define MAXN 64

/* Prints the largest value of every window of k neighbours in a[0..n-1]. */
void window_max(const int a[], int n, int k)
{
    int dq[MAXN];                /* indices; their values decrease front to back */
    int head = 0, tail = 0;      /* the deque is dq[head..tail-1] */
    int i;
    for (i = 0; i < n; i++) {
        if (head < tail && dq[head] <= i - k)
            head++;              /* the front index has left the window */
        while (head < tail && a[dq[tail - 1]] <= a[i])
            tail--;              /* a[i] outlives and outweighs them */
        dq[tail++] = i;
        if (i >= k - 1)
            printf("%d%c", a[dq[head]], i == n - 1 ? '\n' : ' ');
    }
}

int main(void)
{
    int a[8];
    a[0] = 1; a[1] = 3; a[2] = -1; a[3] = -3;
    a[4] = 5; a[5] = 3; a[6] = 6; a[7] = 7;
    window_max(a, 8, 3);
    return 0;
}
