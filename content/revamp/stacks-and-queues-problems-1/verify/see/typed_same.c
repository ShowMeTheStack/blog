#include <stdio.h>
#include <string.h>

#define MAXN 100

/* '#' is the back key: it erases the last typed character, if there is one.
   Writes into out[] what is on the screen after typing s, and returns its length. */
static int typed(const char *s, char out[])
{
    int top = 0, i;
    for (i = 0; s[i] != '\0'; i++) {
        if (s[i] != '#')
            out[top++] = s[i];
        else if (top > 0)
            top--;
    }
    out[top] = '\0';
    return top;
}

int same_text(const char *s, const char *t)
{
    char a[MAXN + 1], b[MAXN + 1];
    typed(s, a);
    typed(t, b);
    return strcmp(a, b) == 0;
}

int main(void)
{
    const char *s = "ab#cd##e", *t = "#a#ae";
    char a[MAXN + 1], b[MAXN + 1];
    typed(s, a);
    typed(t, b);
    printf("%s shows %s\n", s, a);
    printf("%s shows %s\n", t, b);
    printf("same: %s\n", same_text(s, t) ? "yes" : "no");
    return 0;
}
