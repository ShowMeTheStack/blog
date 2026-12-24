#include <stdio.h>

#define MAXN 100000   /* the longest text we allow */

/* s has lowercase letters and the brackets ( and ). Removes the fewest
   brackets so that the brackets left are balanced, writes the result to
   out and returns its length. The positions of the ( still open wait on
   a stack. A ) with nothing open can never be matched: it is dropped at
   once. The ( still on the stack at the end never found a partner: they
   are dropped too. Everything else is copied. */
int fix_brackets(const char *s, char out[])
{
    int st[MAXN];
    char drop[MAXN];
    int top = 0, n = 0, i;
    for (i = 0; s[i] != '\0'; i++) {
        drop[i] = 0;
        if (s[i] == '(') {
            st[top++] = i;
        } else if (s[i] == ')') {
            if (top > 0)
                top--;
            else
                drop[i] = 1;
        }
    }
    while (top > 0)
        drop[st[--top]] = 1;
    for (i = 0; s[i] != '\0'; i++)
        if (!drop[i])
            out[n++] = s[i];
    out[n] = '\0';
    return n;
}

int main(void)
{
    char out[100];
    fix_brackets("a)b(c)d(e(f)g(", out);
    printf("%s\n", out);
    return 0;
}
