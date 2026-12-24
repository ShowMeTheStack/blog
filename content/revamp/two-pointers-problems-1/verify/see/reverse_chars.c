#include <stdio.h>
#include <string.h>

/* Reverses the n characters s[0..n-1] in place. */
void reverse_chars(char s[], int n)
{
    int i = 0, j = n - 1;
    char t;
    while (i < j) {
        t = s[i];
        s[i] = s[j];
        s[j] = t;
        i++;
        j--;
    }
}

int main(void)
{
    char s[] = "stressed";
    reverse_chars(s, (int)strlen(s));
    printf("%s\n", s);
    return 0;
}
