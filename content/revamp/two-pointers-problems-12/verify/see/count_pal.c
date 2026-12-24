#include <stdio.h>
#include <string.h>

/* Counts the substrings of s that read the
   same from both ends. Equal looking substrings
   at different positions count separately. */
int count_pal(const char s[])
{
    int n = (int)strlen(s), c, count = 0;
    for (c = 0; c < 2 * n - 1; c++) {
        int l = c / 2, r = l + c % 2;
        while (l >= 0 && r < n && s[l] == s[r]) {
            count++;
            l--;
            r++;
        }
    }
    return count;
}

int main(void)
{
    const char *s = "abaab";
    printf("%s: %d palindromes\n", s,
           count_pal(s));
    return 0;
}
