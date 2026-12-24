#include <stdio.h>

/* Take exactly k cards from the two ends of c[0..n-1]
   (0 <= k <= n). Returns the largest total possible. */
int end_cards(const int c[], int n, int k)
{
    int w = n - k;  /* cards left behind */
    int total = 0, sum = 0, low, i;
    for (i = 0; i < n; i++)
        total += c[i];
    for (i = 0; i < w; i++)
        sum += c[i];  /* first window */
    low = sum;
    for (i = w; i < n; i++) {  /* slide */
        sum += c[i] - c[i - w];
        if (sum < low)
            low = sum;
    }
    return total - low;
}

int main(void)
{
    int c[] = {4, 9, 1, 2, 3, 8, 6};
    printf("best total: %d\n", end_cards(c, 7, 3));
    return 0;
}
