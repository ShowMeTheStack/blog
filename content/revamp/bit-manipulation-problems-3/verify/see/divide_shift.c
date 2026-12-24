#include <stdio.h>
#include <limits.h>

/* Returns a / b rounded toward 0 without * / or %; b is not 0.
   The one quotient that does not fit an int, INT_MIN / -1,
   is returned as INT_MAX. */
int divide_shift(int a, int b)
{
    unsigned ua, ub, q = 0;
    int neg = (a < 0) != (b < 0), s;
    ua = a < 0 ? 0u - (unsigned)a : (unsigned)a;
    ub = b < 0 ? 0u - (unsigned)b : (unsigned)b;
    for (s = 31; s >= 0; s--) {
        if ((ua >> s) >= ub) {  /* ub * 2^s fits? */
            ua -= ub << s;      /* take it out */
            q |= 1u << s;       /* 2^s joins q */
        }
    }
    if (!neg && q > (unsigned)INT_MAX)
        return INT_MAX;         /* INT_MIN / -1 */
    if (!neg)
        return (int)q;
    if (q > (unsigned)INT_MAX)
        return INT_MIN;         /* INT_MIN / 1 */
    return -(int)q;
}

int main(void)
{
    printf("43 / 5 = %d\n", divide_shift(43, 5));
    printf("-43 / 5 = %d\n", divide_shift(-43, 5));
    return 0;
}
