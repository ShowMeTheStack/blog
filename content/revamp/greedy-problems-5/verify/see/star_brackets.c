#include <stdio.h>

/* s holds len characters, each '(', ')' or '*'. A '*' may stand for '(',
   for ')' or for nothing at all. Returns 1 if some choice for the stars
   makes the brackets balanced, else 0. */
int star_brackets(const char s[], int len)
{
    int lo = 0, hi = 0, i;
    for (i = 0; i < len; i++) {
        if (s[i] == '(') {
            lo++;
            hi++;
        } else if (s[i] == ')') {
            lo--;
            hi--;
        } else {
            lo--;
            hi++;
        }
        if (hi < 0)
            return 0;
        if (lo < 0)
            lo = 0;
    }
    return lo == 0;
}

int main(void)
{
    printf("((*)*)) : %s\n", star_brackets("((*)*))", 7) ? "yes" : "no");
    printf("(*((    : %s\n", star_brackets("(*((", 4) ? "yes" : "no");
    return 0;
}
