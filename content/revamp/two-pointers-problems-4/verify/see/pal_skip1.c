#include <stdio.h>
#include <string.h>

/* 1 if s[i..j] reads the same from both ends. */
static int is_pal(const char s[], int i, int j)
{
    while (i < j) {
        if (s[i] != s[j])
            return 0;
        i++;
        j--;
    }
    return 1;
}

/* 1 if s is a palindrome, or becomes one when at most
   one character is dropped. */
int pal_skip1(const char s[])
{
    int i = 0, j = (int)strlen(s) - 1;
    while (i < j) {
        if (s[i] != s[j])
            return is_pal(s, i + 1, j)
                || is_pal(s, i, j - 1);
        i++;
        j--;
    }
    return 1;
}

int main(void)
{
    const char *s = "abcdcbxa";
    printf("%s: %s\n", s, pal_skip1(s) ? "yes" : "no");
    return 0;
}
