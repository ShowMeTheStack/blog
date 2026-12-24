#include <stdio.h>
#include <string.h>

/* Finds the longest substring of s that reads
   the same from both ends. Returns its length
   and stores where it starts in *start (the
   leftmost one when several are longest). */
int longest_pal(const char s[], int *start)
{
    int n = (int)strlen(s), c, best = 0;
    *start = 0;
    for (c = 0; c < 2 * n - 1; c++) {
        int l = c / 2, r = l + c % 2;
        while (l >= 0 && r < n && s[l] == s[r]) {
            l--;
            r++;
        }
        /* s[l + 1 .. r - 1] is the palindrome */
        if (r - l - 1 > best) {
            best = r - l - 1;
            *start = l + 1;
        }
    }
    return best;
}

int main(void)
{
    const char *s = "bananas";
    int t, start, len = longest_pal(s, &start);
    printf("%s: length %d, starts at %d: ",
           s, len, start);
    for (t = start; t < start + len; t++)
        putchar(s[t]);
    printf("\n");
    return 0;
}
