#include <stdio.h>

/* 1 if the characters of s appear in t in the same
   order, not necessarily next to each other. */
int is_subseq(const char s[], const char t[])
{
    int i = 0, j;
    for (j = 0; t[j] != '\0' && s[i] != '\0'; j++)
        if (t[j] == s[i])
            i++;
    return s[i] == '\0';
}

int main(void)
{
    const char *s = "cat", *t = "concatenate";
    printf("%s in %s: %s\n", s, t,
           is_subseq(s, t) ? "yes" : "no");
    return 0;
}
