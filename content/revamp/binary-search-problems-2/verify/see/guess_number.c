#include <stdio.h>

int secret;       /* the hidden number */
int asked = 0;    /* how many questions we have asked */

/* 0 if x is the secret, 1 if the secret is bigger than x,
   -1 if the secret is smaller than x */
int judge(int x)
{
    asked++;
    if (x == secret)
        return 0;
    return secret > x ? 1 : -1;
}

/* the secret is in 1..n; find it */
int guess_number(int n)
{
    int lo = 1, hi = n, mid, r;
    while (lo <= hi) {
        mid = lo + (hi - lo) / 2;
        r = judge(mid);
        if (r == 0)
            return mid;
        if (r > 0)
            lo = mid + 1;
        else
            hi = mid - 1;
    }
    return -1;
}

int main(void)
{
    int r;
    secret = 37;
    r = guess_number(50);
    printf("the secret is %d, found with %d questions\n", r, asked);
    return 0;
}
