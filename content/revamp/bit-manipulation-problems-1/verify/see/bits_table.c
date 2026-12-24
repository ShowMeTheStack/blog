#include <stdio.h>

/* ans[i] = number of 1 bits of i, for i = 0..n. ans must hold n + 1 ints. */
void bits_table(int n, int ans[])
{
    int i;
    ans[0] = 0;
    for (i = 1; i <= n; i++)
        ans[i] = ans[i >> 1] + (i & 1);
}

int main(void)
{
    int ans[9], i;
    bits_table(8, ans);
    for (i = 0; i <= 8; i++)
        printf("%d%c", ans[i], i == 8 ? '\n' : ' ');
    return 0;
}
