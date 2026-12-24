#include <stdio.h>

#define MAXN 100

/* s is a valid formula of at most MAXN characters: non-negative whole
   numbers, the operators + - * /, and spaces; no brackets. * and / are
   done before + and -, equal operators from left to right, and division
   cuts toward 0 as C does. Returns the value.
   The terms of the sum are collected on a stack: after + the number is
   pushed, after - its negative is pushed, and * or / change the term
   on top. The answer is the sum of the stack. */
int calc_four(const char *s)
{
    int st[MAXN];
    int top = 0, num = 0, sum = 0, i;
    char op = '+';
    for (i = 0; ; i++) {
        char c = s[i];
        if (c == ' ')
            continue;
        if (c >= '0' && c <= '9') {
            num = num * 10 + (c - '0');
            continue;
        }
        /* operator or the end: term ends */
        if (op == '+')
            st[top++] = num;
        else if (op == '-')
            st[top++] = -num;
        else if (op == '*')
            st[top - 1] = st[top - 1] * num;
        else
            st[top - 1] = st[top - 1] / num;
        if (c == '\0')
            break;
        op = c;
        num = 0;
    }
    for (i = 0; i < top; i++)
        sum += st[i];
    return sum;
}

int main(void)
{
    const char *s = "14 - 3 * 4 + 20 / 6";
    printf("\"%s\" = %d\n", s, calc_four(s));
    return 0;
}
