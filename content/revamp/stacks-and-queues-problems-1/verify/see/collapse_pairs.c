#include <stdio.h>

#define MAXN 100

/* Removes every 2 equal letters standing side by side,
   again and again, until no such pair is left. The
   letters that survive go into out as a C string;
   returns how many there are. */
int collapse_pairs(const char *s, char out[])
{
    int top = 0, i;

    for (i = 0; s[i] != '\0'; i++) {
        if (top > 0 && out[top - 1] == s[i])
            top--;
        else
            out[top++] = s[i];
    }
    out[top] = '\0';
    return top;
}

int main(void)
{
    char out[MAXN + 1];
    int n = collapse_pairs("mississippi", out);

    printf("mississippi -> \"%s\", length %d\n", out, n);
    return 0;
}
