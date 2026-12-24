/* Writes s in r zigzag rows (down a column, then up the
   diagonal) and reads the rows one after another. The
   pattern repeats every cycle = 2r - 2 characters: row k
   holds s[j] for j = k, k + cycle, ... and the middle rows
   also hold the up-stroke character s[j + cycle - 2k]. */
#include <stdio.h>
#include <string.h>

void zigzag(const char *s, int r, char *out)
{
    int n = (int)strlen(s);
    int cycle = 2 * r - 2, k, j, i, m = 0;

    if (r == 1 || r >= n) {
        strcpy(out, s);
        return;
    }
    for (k = 0; k < r; k++) {
        for (j = k; j < n; j += cycle) {
            out[m++] = s[j];
            i = j + cycle - 2 * k;
            if (k > 0 && k < r - 1 && i < n)
                out[m++] = s[i];
        }
    }
    out[m] = '\0';
}

int main(void)
{
    char out[64];

    zigzag("ALGORITHMS", 3, out);
    printf("ALGORITHMS in 3 rows: %s\n", out);
    zigzag("ALGORITHMS", 4, out);
    printf("ALGORITHMS in 4 rows: %s\n", out);
    zigzag("ALGORITHMS", 1, out);
    printf("ALGORITHMS in 1 row:  %s\n", out);
    return 0;
}
