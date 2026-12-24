#include <stdio.h>
#include <string.h>

#define M 1000000007

/* a + b and a - b modulo M, a and b already below M
   (2 * M still fits in an int) */
static int addmod(int a, int b)
{
    int s = a + b;
    return s >= M ? s - M : s;
}

static int submod(int a, int b)
{
    return a >= b ? a - b : a - b + M;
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

/* s holds digits '0'..'9'. Counts the ways to pick 5
   positions p1 < p2 < p3 < p4 < p5 whose digits read the
   same backwards, modulo M. The middle position k is the
   loop variable. left[a][b] = pairs i < j < k with digits
   a then b; right[b][a] = pairs k < l < m with digits
   b then a. An outer pair a..a and an inner pair b..b
   fit round k in left[a][b] * right[b][a] ways. */
int pal5_count(const char *s)
{
    int left[10][10], right[10][10];
    int cl[10], cr[10];
    int n = (int)strlen(s);
    int k, a, b, c, add, total = 0;
    memset(left, 0, sizeof left);
    memset(right, 0, sizeof right);
    memset(cl, 0, sizeof cl);
    memset(cr, 0, sizeof cr);
    for (k = n - 1; k >= 0; k--) {
        c = s[k] - '0';
        for (a = 0; a < 10; a++)
            right[c][a] =
                addmod(right[c][a], cr[a]);
        cr[c]++;
    }
    for (k = 0; k < n; k++) {
        c = s[k] - '0';
        cr[c]--;
        for (a = 0; a < 10; a++)
            right[c][a] =
                submod(right[c][a], cr[a]);
        for (a = 0; a < 10; a++)
            for (b = 0; b < 10; b++) {
                add = mulmod(left[a][b],
                             right[b][a]);
                total = addmod(total, add);
            }
        for (a = 0; a < 10; a++)
            left[a][c] =
                addmod(left[a][c], cl[a]);
        cl[c]++;
    }
    return total;
}

int main(void)
{
    printf("1221221: %d\n", pal5_count("1221221"));
    printf("1234567: %d\n", pal5_count("1234567"));
    return 0;
}
