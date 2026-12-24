#include <stdio.h>

#define MAXN 100

/* s is a valid formula of at most MAXN characters: non-negative whole
   numbers, the operators + - * /, round brackets and spaces; no sign
   stands in front of a number. * and / are done before + and -, equal
   operators from left to right, division cuts toward 0 as C does.
   Returns the value.
   Two stacks: vals holds the numbers and the finished parts, ops holds
   the operators and the ( that are still waiting. An operator waits
   until something that binds less tightly, or a ), or the end comes. */
typedef struct {
    int vals[MAXN];
    int vt;
    char ops[MAXN];
    int ot;
} Calc;

static int digit(char c)
{
    return c >= '0' && c <= '9';
}

static int prec(char c)
{
    if (c == '*' || c == '/')
        return 2;
    if (c == '+' || c == '-')
        return 1;
    return 0;   /* the ( */
}

/* pop one operator and its two values, push the result */
static void reduce(Calc *k)
{
    int b = k->vals[--k->vt];
    int a = k->vals[--k->vt];
    char op = k->ops[--k->ot];
    int r;
    if (op == '+')
        r = a + b;
    else if (op == '-')
        r = a - b;
    else if (op == '*')
        r = a * b;
    else
        r = a / b;
    k->vals[k->vt++] = r;
}

int calc_full(const char *s)
{
    Calc k;
    int i;
    k.vt = 0;
    k.ot = 0;
    for (i = 0; s[i] != '\0'; i++) {
        char c = s[i];
        if (c == ' ')
            continue;
        if (digit(c)) {
            int num = c - '0';
            while (digit(s[i + 1]))
                num = 10 * num + s[++i] - '0';
            k.vals[k.vt++] = num;
        } else if (c == '(') {
            k.ops[k.ot++] = c;
        } else if (c == ')') {
            while (k.ops[k.ot - 1] != '(')
                reduce(&k);
            k.ot--;   /* drop the ( */
        } else {      /* + - * / */
            while (k.ot > 0 &&
                   prec(k.ops[k.ot - 1]) >= prec(c))
                reduce(&k);
            k.ops[k.ot++] = c;
        }
    }
    while (k.ot > 0)
        reduce(&k);
    return k.vals[0];
}

int main(void)
{
    const char *s = "2 * (3 + 4) - 20 / (1 + 4) * 3";
    printf("\"%s\" = %d\n", s, calc_full(s));
    return 0;
}
