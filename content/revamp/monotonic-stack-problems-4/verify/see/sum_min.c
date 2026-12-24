#include <stdio.h>

#define MAXN 1000
#define M 1000000007

/* a + b modulo M, a and b already below M (from the number theory
   episode: 2 * M still fits in an int) */
static int addmod(int a, int b)
{
    int s = a + b;
    return s >= M ? s - M : s;
}

/* a * b modulo M with no value above 2 * M: double a, halve b */
static int mulmod(int a, int b)
{
    int r = 0;
    while (b > 0) {
        if (b % 2 == 1)
            r = addmod(r, a);
        a = addmod(a, a);
        b = b / 2;
    }
    return r;
}

/* a holds n positive whole numbers (n at most MAXN). Returns the sum
   of the smallest value of every subarray, modulo M.
   left[i] = how many places the start can take so that a[i] is the
   rightmost minimum: back to the previous STRICTLY smaller value.
   right[i] = places for the end: up to the next smaller OR EQUAL. */
int sum_min(const int a[], int n)
{
    int left[MAXN], right[MAXN], st[MAXN];
    int top = 0, i, total = 0;
    for (i = 0; i < n; i++) {
        while (top > 0 && a[st[top - 1]] >= a[i])
            top--;
        left[i] = i - (top > 0 ? st[top - 1] : -1);
        st[top++] = i;
    }
    top = 0;
    for (i = n - 1; i >= 0; i--) {
        while (top > 0 && a[st[top - 1]] > a[i])
            top--;
        right[i] = (top > 0 ? st[top - 1] : n) - i;
        st[top++] = i;
    }
    for (i = 0; i < n; i++) {
        int both = left[i] * right[i];
        total = addmod(total, mulmod(a[i], both));
    }
    return total;
}

int main(void)
{
    int a[] = {4, 2, 5, 2, 3};
    printf("sum of minimums = %d\n", sum_min(a, 5));
    return 0;
}
