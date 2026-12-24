/* col_label.c: the spreadsheet label of a column number: 1 is A, 26 is Z, 27 is AA, 52 is AZ, 2026 is BYX. */
#include <stdio.h>

/* writes the label of column n (n >= 1) into out and returns its length */
int col_label(int n, char *out)
{
    char rev[16];
    int len = 0, i;
    while (n > 0) {
        n--;                            /* letters mean 1..26, so step down to 0..25 first */
        rev[len++] = (char)('A' + n % 26);
        n /= 26;
    }
    for (i = 0; i < len; i++)           /* the letters came out last first */
        out[i] = rev[len - 1 - i];
    out[len] = '\0';
    return len;
}

int main(void)
{
    int cols[] = { 1, 26, 27, 52, 702, 703, 2026 };
    char label[16];
    int i;
    for (i = 0; i < 7; i++) {
        col_label(cols[i], label);
        printf("%d -> %s\n", cols[i], label);
    }
    return 0;
}
