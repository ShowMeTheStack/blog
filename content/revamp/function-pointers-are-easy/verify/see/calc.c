#include <stdio.h>
#include <limits.h>

typedef int (*binop)(int, int);

static int add(int a, int b) { return a + b; }
static int sub(int a, int b) { return a - b; }
static int mul(int a, int b) { return a * b; }
static int quo(int a, int b) { return a / b; }

static binop ops[UCHAR_MAX + 1];

int main(void) {
    int a, b;
    char c;
    ops['+'] = add;
    ops['-'] = sub;
    ops['*'] = mul;
    ops['/'] = quo;
    while (scanf("%d %c %d", &a, &c, &b) == 3) {
        binop f = ops[(unsigned char)c];
        if (f == NULL)
            printf("%d %c %d: unknown operator\n", a, c, b);
        else if (f == quo && b == 0)
            printf("%d / 0: division by zero\n", a);
        else
            printf("%d %c %d = %d\n", a, c, b, f(a, b));
    }
    return 0;
}
