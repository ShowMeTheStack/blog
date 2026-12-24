#include <stdio.h>

#define MAXN 100

/* s holds only ( and ), at most MAXN of them. Returns the length of
   the longest piece of s that is balanced. The stack holds positions:
   at the bottom a base, the position of the last ')' that found no
   partner (-1 before any), above it every '(' still open. */
int longest_balanced(const char *s)
{
    int st[MAXN + 1];
    int top = 0, best = 0, i;
    st[top++] = -1;
    for (i = 0; s[i] != '\0'; i++) {
        if (s[i] == '(') {
            st[top++] = i;
        } else {
            top--;
            if (top == 0)
                st[top++] = i;
            else if (i - st[top - 1] > best)
                best = i - st[top - 1];
        }
    }
    return best;
}

int main(void)
{
    const char *s = "()(()))(()";
    printf("\"%s\" -> %d\n", s, longest_balanced(s));
    return 0;
}
