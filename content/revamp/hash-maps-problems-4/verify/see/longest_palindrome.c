#include <stdio.h>

/* Length of the longest palindrome that can be built
   from the letters of s, each letter used at most
   once. 'A' and 'a' are different letters. */
int longest_palindrome(const char s[])
{
    int cnt[256] = {0}, i, len = 0, odd = 0;
    for (i = 0; s[i]; i++)
        cnt[(unsigned char)s[i]]++;
    for (i = 0; i < 256; i++) {
        len += cnt[i] / 2 * 2;    /* every pair */
        if (cnt[i] % 2 == 1)
            odd = 1;          /* for the middle */
    }
    return len + odd;
}

int main(void)
{
    printf("abracadabra: %d\n", longest_palindrome("abracadabra"));
    printf("Aa: %d\n", longest_palindrome("Aa"));
    return 0;
}
