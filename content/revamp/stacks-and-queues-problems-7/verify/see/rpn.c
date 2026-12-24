#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAXN 100

/* tok[0..n-1] is a valid postfix expression: numbers, possibly negative like
   "-4", and the operators + - * /. Division cuts toward zero, as C does.
   Returns the value. */
static int is_op(const char *t)
{
    return t[1] == '\0' &&
           strchr("+-*/", t[0]) != NULL;
}

int eval_rpn(const char *tok[], int n)
{
    int st[MAXN];
    int top = 0, i;
    for (i = 0; i < n; i++) {
        if (is_op(tok[i])) {
            int b = st[--top];
            int a = st[--top];
            switch (tok[i][0]) {
            case '+': st[top++] = a + b; break;
            case '-': st[top++] = a - b; break;
            case '*': st[top++] = a * b; break;
            default:  st[top++] = a / b; break;
            }
        } else {
            st[top++] = atoi(tok[i]);
        }
    }
    return st[0];
}

int main(void)
{
    const char *e[] = {"9", "3", "-", "-4", "*", "8", "3", "/", "+"};
    printf("value %d\n", eval_rpn(e, 9));
    return 0;
}
