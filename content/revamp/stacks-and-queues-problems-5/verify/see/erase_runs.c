#include <stdio.h>

#define MAXN 1000

/* s has lowercase letters. Whenever k equal letters stand in a row
   they are erased, and the two sides close up, which may make a new
   run. Repeat until no run of k is left. Writes the final text to
   out (at least as big as s), returns its length. k >= 2. */
int erase_runs(const char *s, int k, char out[])
{
    int cnt[MAXN];
    int top = 0, i;

    for (i = 0; s[i] != '\0'; i++) {
        if (top > 0 && out[top - 1] == s[i])
            cnt[top] = cnt[top - 1] + 1;
        else
            cnt[top] = 1;
        out[top++] = s[i];
        if (cnt[top - 1] == k)
            top -= k;
    }
    out[top] = '\0';
    return top;
}

int main(void)
{
    char out[MAXN + 1];

    erase_runs("abbcccbbad", 3, out);
    printf("%s\n", out);
    return 0;
}
