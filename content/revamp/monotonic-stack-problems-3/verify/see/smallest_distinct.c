#include <stdio.h>

/* s holds lowercase letters. Delete letters so that every
   distinct letter of s stays exactly once, in its original
   order, and the word left is the smallest in dictionary
   order. Writes it into out. out is used as the stack:
   out[0..top-1] is the word built so far. */
void smallest_distinct(const char *s, char out[])
{
    int last[26], used[26] = {0};
    int top = 0, i, c;
    for (i = 0; s[i] != '\0'; i++)
        last[s[i] - 'a'] = i;  /* last position */
    for (i = 0; s[i] != '\0'; i++) {
        c = s[i] - 'a';
        if (used[c])
            continue;  /* already in the word */
        /* a smaller letter comes: drop a bigger one,
           but only if it comes again later */
        while (top > 0 && out[top - 1] > s[i]
               && last[out[top - 1] - 'a'] > i)
            used[out[--top] - 'a'] = 0;
        out[top++] = s[i];
        used[c] = 1;
    }
    out[top] = '\0';
}

int main(void)
{
    char out[27];
    smallest_distinct("bcabdcb", out);
    printf("%s\n", out);
    return 0;
}
