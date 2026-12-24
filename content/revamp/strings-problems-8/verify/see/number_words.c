#include <stdio.h>
#include <string.h>

/* English names of the pieces */
static const char *small[] = {
    "", "One", "Two", "Three", "Four",
    "Five", "Six", "Seven", "Eight", "Nine",
    "Ten", "Eleven", "Twelve", "Thirteen",
    "Fourteen", "Fifteen", "Sixteen",
    "Seventeen", "Eighteen", "Nineteen" };
static const char *tens[] = {
    "", "", "Twenty", "Thirty", "Forty",
    "Fifty", "Sixty", "Seventy", "Eighty",
    "Ninety" };
static const char *scale[] = {
    "", "Thousand", "Million", "Billion" };

/* appends w to out, a space between */
static void put(char *out, const char *w)
{
    if (w[0] == '\0')
        return;
    if (out[0] != '\0')
        strcat(out, " ");
    strcat(out, w);
}

/* the words of one group g, 1 to 999 */
static void group_words(int g, char *out)
{
    if (g >= 100) {
        put(out, small[g / 100]);
        put(out, "Hundred");
        g %= 100;
    }
    if (g >= 20) {
        put(out, tens[g / 10]);
        g %= 10;
    }
    put(out, small[g]);  /* 0 adds nothing */
}

/* n from 0 to 2147483647, in words */
void number_words(int n, char *out)
{
    int g[4], k = 0, i;

    out[0] = '\0';
    if (n == 0) {
        strcpy(out, "Zero");
        return;
    }
    while (n > 0) {       /* g[0]: last 3 */
        g[k++] = n % 1000;
        n /= 1000;
    }
    for (i = k - 1; i >= 0; i--) {
        if (g[i] == 0)   /* empty: no word */
            continue;
        group_words(g[i], out);
        put(out, scale[i]);
    }
}

int main(void)
{
    static const int x[] = { 3020452, 0, 115, 1000010, 2147483647 };
    char out[128];
    int i;

    for (i = 0; i < 5; i++) {
        number_words(x[i], out);
        printf("%d: %s\n", x[i], out);
    }
    return 0;
}
