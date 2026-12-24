#include <stdio.h>

#define MAXN 100000   /* at most 100000 days */

/* t[0..n-1] are the temperatures of n days. wait[i] is the number of days
   after day i until a strictly warmer day, or 0 if no warmer day follows.
   The stack holds the days still waiting; their temperatures never rise
   from the bottom to the top. */
void days_to_warmer(const int t[], int n,
                    int wait[])
{
    int st[MAXN];
    int top = 0, i;
    for (i = 0; i < n; i++) {
        wait[i] = 0;
        while (top > 0 && t[st[top - 1]] < t[i]) {
            int j = st[--top];
            wait[j] = i - j;
        }
        st[top++] = i;
    }
}

int main(void)
{
    int t[] = {31, 29, 33, 30, 30, 36, 28, 34};
    int wait[8], i;
    days_to_warmer(t, 8, wait);
    for (i = 0; i < 8; i++)
        printf("day %d, %d degrees: wait %d\n", i, t[i], wait[i]);
    return 0;
}
