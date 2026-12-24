#include <stdio.h>
#include <string.h>

/* 1 if c is a vowel, in either case. */
static int is_vowel(char c)
{
    if (c == '\0')
        return 0;
    return strchr("aeiouAEIOU", c) != NULL;
}

/* Reverses the order of the vowels of s, in place.
   Every other character stays where it is. */
void reverse_vowels(char s[])
{
    int i = 0, j = (int)strlen(s) - 1;
    while (i < j) {
        if (!is_vowel(s[i]))
            i++;
        else if (!is_vowel(s[j]))
            j--;
        else {
            char t = s[i];
            s[i] = s[j];
            s[j] = t;
            i++;
            j--;
        }
    }
}

int main(void)
{
    char s[] = "education";
    reverse_vowels(s);
    printf("%s\n", s);
    return 0;
}
