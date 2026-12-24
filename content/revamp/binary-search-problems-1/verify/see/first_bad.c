#include <stdio.h>

int bad_from;     /* versions bad_from, bad_from + 1, ... are bad */
int calls = 0;    /* how many times we asked */

int is_bad(int v)
{
    calls++;
    return v >= bad_from;
}

/* versions 1..n, version n is bad; return the first bad one */
int first_bad(int n)
{
    int lo = 1, hi = n, mid;
    while (lo < hi) {
        mid = lo + (hi - lo) / 2;
        if (is_bad(mid))
            hi = mid;           /* mid may be the first bad one */
        else
            lo = mid + 1;       /* mid is good, so is all before it */
    }
    return lo;
}

int main(void)
{
    int r;
    bad_from = 13;
    r = first_bad(20);
    printf("first bad version %d after %d calls\n", r, calls);
    return 0;
}
