#include <stdio.h>

#define MAXN 100

/* Bars of width 1 with heights h[0..n-1]. Returns the
   area of the largest rectangle that fits under them.
   The stack holds positions of bars whose heights rise
   from bottom to top. When a lower bar arrives (or the
   end, as a bar of height 0) every taller bar on the
   stack is popped: it is the lowest bar of a rectangle
   that reaches from the bar below it on the stack
   (exclusive) to the arriving bar i (exclusive). */
int hist_rect(const int h[], int n)
{
    int st[MAXN + 1];
    int top = 0, i, best = 0;
    for (i = 0; i <= n; i++) {
        int cur = i < n ? h[i] : 0;
        while (top > 0 && h[st[top - 1]] >= cur) {
            int k = st[--top];
            int left = top > 0 ? st[top - 1] : -1;
            int area = h[k] * (i - left - 1);
            if (area > best)
                best = area;
        }
        st[top++] = i;
    }
    return best;
}

int main(void)
{
    int h[] = {2, 4, 3, 5, 1, 6, 2};
    printf("largest rectangle: %d\n", hist_rect(h, 7));
    return 0;
}
