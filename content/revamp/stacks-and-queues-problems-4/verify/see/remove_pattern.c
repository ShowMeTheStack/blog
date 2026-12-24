#include <stdio.h>
#include <string.h>

/* Deletes the leftmost copy of the pattern p from the text s, again and
   again, until no copy is left; writes the final text into out and
   returns its length. out works as a stack of characters: every
   character of s is pushed, and when the top m characters spell p they
   are popped together. */
int remove_pattern(const char *s, const char *p,
                   char out[])
{
    int m = (int)strlen(p);
    int n = 0, i, j;
    for (i = 0; s[i] != '\0'; i++) {
        out[n++] = s[i];
        if (n < m)
            continue;
        for (j = 0; j < m; j++)
            if (out[n - m + j] != p[j])
                break;
        if (j == m)
            n -= m;
    }
    out[n] = '\0';
    return n;
}

int main(void)
{
    char out[100];
    remove_pattern("xccatatcaty", "cat", out);
    printf("%s\n", out);
    return 0;
}
