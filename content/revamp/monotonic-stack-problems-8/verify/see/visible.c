#include <stdio.h>

#define MAXN 100

/* n people stand in a line, heights h[0..n-1], all
   different. Person i can see person j (j > i) when
   everyone standing between them is shorter than
   both of them. cnt[i] = how many people i can see
   to the right. The stack holds the heights of the
   people to the right of i that are still visible
   from the left; they grow from the top to the
   bottom. Walk from the right end to the left. */
void visible(const int h[], int n, int cnt[])
{
    int st[MAXN];           /* heights, a stack */
    int top = 0, i;
    for (i = n - 1; i >= 0; i--) {
        cnt[i] = 0;
        /* shorter people: i sees them, and from
           now on i hides them */
        while (top > 0 && st[top - 1] < h[i]) {
            top--;
            cnt[i]++;
        }
        /* the first taller person is seen too */
        if (top > 0)
            cnt[i]++;
        st[top++] = h[i];
    }
}

int main(void)
{
    int h[] = {8, 3, 6, 2, 9, 4, 7};
    int cnt[7], i;
    visible(h, 7, cnt);
    for (i = 0; i < 7; i++)
        printf("height %d sees %d\n", h[i], cnt[i]);
    return 0;
}
