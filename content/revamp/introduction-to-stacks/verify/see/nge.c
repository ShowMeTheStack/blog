#include <stdio.h>

#define MAXN 64

int pushes = 0, pops = 0;

/* nxt[i] = index of the first element right of i that is larger than a[i],
   or n if there is none (n is not a valid index, so it cannot be mistaken) */
void next_greater(const int a[], int n, int nxt[])
{
    int stack[MAXN];              /* indices still waiting for an answer */
    int top = -1;
    int i;
    for (i = 0; i < n; i++) {
        while (top >= 0 && a[stack[top]] < a[i]) {
            nxt[stack[top]] = i;  /* a[i] answers the index on top */
            top--;
            pops++;
        }
        stack[++top] = i;         /* i waits for its own answer */
        pushes++;
    }
    while (top >= 0)
        nxt[stack[top--]] = n;    /* nothing larger came */
}

int main(void)
{
    int a[8];
    int n = 8, nxt[MAXN];
    int i;
    a[0] = 3; a[1] = 1; a[2] = 4; a[3] = 1;
    a[4] = 5; a[5] = 9; a[6] = 2; a[7] = 6;
    next_greater(a, n, nxt);
    printf("value  next greater\n");
    for (i = 0; i < n; i++) {
        if (nxt[i] == n)
            printf("%5d  none\n", a[i]);
        else
            printf("%5d  %d\n", a[i], a[nxt[i]]);
    }
    printf("pushes %d, pops %d\n", pushes, pops);
    return 0;
}
