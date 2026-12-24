#include <stdio.h>

/* digits of N = 345, most significant first */
int dig[3] = {3, 4, 5};
int len = 3, target = 10;
int memo[3][20], seen[3][20];

/* numbers that fill positions pos .. len-1 and bring the digit sum to target;
   tight means every digit so far equals N's digit, so the next one is capped */
int go(int pos, int sum, int tight) {
    int hi, d, r;
    if (sum > target) return 0;
    if (pos == len) return sum == target;
    if (!tight && seen[pos][sum]) return memo[pos][sum];
    hi = tight ? dig[pos] : 9;
    r = 0;
    for (d = 0; d <= hi; d++)
        r += go(pos + 1, sum + d, tight && d == hi);
    if (!tight) {
        seen[pos][sum] = 1;
        memo[pos][sum] = r;
    }
    return r;
}

int main(void) {
    printf("x in [0, 345] with digit sum 10: %d\n", go(0, 0, 1));
    return 0;
}
