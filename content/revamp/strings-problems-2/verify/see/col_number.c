/* col_number.c: the column number of a spreadsheet label: A is 1, Z is 26, AA is 27, AZ is 52, BYX is 2026. */
#include <stdio.h>

int col_number(const char *s)
{
    int r = 0, i;
    for (i = 0; s[i] != '\0'; i++)      /* left to right: each letter is a base 26 digit from 1 to 26 */
        r = r * 26 + (s[i] - 'A' + 1);
    return r;
}

int main(void)
{
    const char *labels[] = { "A", "Z", "AA", "AZ", "ZZ", "AAA", "BYX" };
    int i;
    for (i = 0; i < 7; i++)
        printf("%s -> %d\n", labels[i], col_number(labels[i]));
    return 0;
}
