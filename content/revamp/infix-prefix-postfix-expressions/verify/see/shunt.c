#include <ctype.h>
#include <stdio.h>
#include <string.h>

#define MAX 64

int prec(char op)
{
    switch (op) {
    case '^': return 3;
    case '*': case '/': return 2;
    case '+': case '-': return 1;
    default:  return 0;            /* '(' is a fence: nothing pops it */
    }
}

/* does the operator on top leave before c is pushed? */
int pops(char top_op, char c)
{
    if (c == '^')                  /* right associative: only higher leaves */
        return prec(top_op) > prec(c);
    return prec(top_op) >= prec(c);    /* left associative: equal leaves too */
}

/* postfix of in into out; 0 if in is not a well-formed expression */
int to_postfix(const char *in, char *out)
{
    char ops[MAX];
    int top = -1, k = 0, i;
    int want_operand = 1;          /* an operand or '(' must come next */
    char c;
    if (strlen(in) >= MAX)
        return 0;
    for (i = 0; in[i] != '\0'; i++) {
        c = in[i];
        if (isalnum((unsigned char)c)) {
            if (!want_operand)
                return 0;          /* two operands in a row */
            out[k++] = c;
            want_operand = 0;
        } else if (c == '(') {
            if (!want_operand)
                return 0;          /* an operand right before '(' */
            ops[++top] = c;
        } else if (c == ')') {
            if (want_operand)
                return 0;          /* "()" or an operator before ')' */
            while (top >= 0 && ops[top] != '(')
                out[k++] = ops[top--];
            if (top < 0)
                return 0;          /* no '(' to match */
            top--;
        } else if (strchr("+-*/^", c)) {
            if (want_operand)
                return 0;          /* no left operand */
            while (top >= 0 && pops(ops[top], c))
                out[k++] = ops[top--];
            ops[++top] = c;
            want_operand = 1;
        } else
            return 0;              /* a character we do not know */
    }
    if (want_operand)
        return 0;                  /* empty, or ends with an operator */
    while (top >= 0) {
        if (ops[top] == '(')
            return 0;              /* a bracket never closed */
        out[k++] = ops[top--];
    }
    out[k] = '\0';
    return 1;
}

int main(void)
{
    const char *tests[] = {"A^B^C", "2^3^2", "A+B*(C^D-E)", "(A+B)+C-(D-E)^F",
                           "a+b*c-d/e", "a+*b", "(a+b", "a+b)", "ab+"};
    char out[MAX];
    int i;
    for (i = 0; i < 9; i++) {
        if (to_postfix(tests[i], out))
            printf("%-16s -> %s\n", tests[i], out);
        else
            printf("%-16s -> error\n", tests[i]);
    }
    return 0;
}
