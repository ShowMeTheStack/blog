#include <ctype.h>
#include <stdio.h>
#include <string.h>

/* 1 if s reads the same backwards when only letters and digits are
   kept and upper and lower case are treated as equal, else 0. */
int is_palindrome(const char s[])
{
    int i = 0, j = (int)strlen(s) - 1;
    while (i < j) {
        /* skip what is not a letter or a digit */
        while (i < j && !isalnum((unsigned char)s[i]))
            i++;
        while (i < j && !isalnum((unsigned char)s[j]))
            j--;
        if (tolower((unsigned char)s[i]) !=
            tolower((unsigned char)s[j]))
            return 0;
        i++;
        j--;
    }
    return 1;
}

int main(void)
{
    int r;
    r = is_palindrome("No lemon, no melon");
    printf("%d\n", r);
    r = is_palindrome("Not a palindrome");
    printf("%d\n", r);
    return 0;
}
