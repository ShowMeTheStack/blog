#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAXN 50

/* strcmp the other way: biggest first */
static int by_desc(const void *x,
                   const void *y)
{
    return strcmp((const char *)y,
                  (const char *)x);
}

/* s[0..n-1] is balanced. out = the largest
   string reachable by swapping neighbouring
   balanced blocks, any number of times. */
void largest_blocks(const char *s, int n,
                    char *out)
{
    char blk[MAXN / 2][MAXN + 1];
    char inner[MAXN + 1];
    int bal = 0, start = 0, nb = 0, i;

    out[0] = '\0';
    for (i = 0; i < n; i++) {
        bal += s[i] == '1' ? 1 : -1;
        if (bal == 0) {   /* a block ends */
            largest_blocks(s + start + 1,
                i - start - 1, inner);
            blk[nb][0] = '1';
            strcpy(blk[nb] + 1, inner);
            strcat(blk[nb], "0");
            nb++;
            start = i + 1;
        }
    }
    qsort(blk, (size_t)nb, sizeof blk[0],
          by_desc);
    for (i = 0; i < nb; i++)
        strcat(out, blk[i]);
}

int main(void)
{
    static const char *s[] = { "101101011000", "101100", "111000", "10" };
    char out[MAXN + 1];
    int i;

    for (i = 0; i < 4; i++) {
        largest_blocks(s[i], (int)strlen(s[i]), out);
        printf("%s -> %s\n", s[i], out);
    }
    return 0;
}
