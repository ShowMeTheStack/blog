#include <stdio.h>

/* s holds len lower case letters. Cut it into as many parts as possible so
   that no letter appears in 2 different parts. Writes the part lengths into
   out[], left to right, and returns how many parts there are. */
int cut_parts(const char s[], int len, int out[])
{
    int last[26] = {0}, i, end = 0, start = 0, parts = 0;
    for (i = 0; i < len; i++)
        last[s[i] - 'a'] = i;
    for (i = 0; i < len; i++) {
        if (last[s[i] - 'a'] > end)
            end = last[s[i] - 'a'];
        if (i == end) {
            out[parts++] = end - start + 1;
            start = i + 1;
        }
    }
    return parts;
}

static void show(const char s[], int len)
{
    int out[64], k, i;
    k = cut_parts(s, len, out);
    printf("%s: %d parts, sizes", s, k);
    for (i = 0; i < k; i++)
        printf(" %d", out[i]);
    printf("\n");
}

int main(void)
{
    show("cabcadeffeghg", 13);
    show("abab", 4);
    return 0;
}
