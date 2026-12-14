#include <stdio.h>

int main(void) {
    double a, b;
    char op;
    if (scanf("%lf %c %lf", &a, &op, &b) != 3) {
        printf("usage: number op number\n");
        return 1;
    }
    switch (op) {
    case '+': printf("%g\n", a + b); break;
    case '-': printf("%g\n", a - b); break;
    case '*':
    case 'x': printf("%g\n", a * b); break;
    case '/':
        if (b == 0) {
            printf("division by zero\n");
            return 1;
        }
        printf("%g\n", a / b); break;
    default:
        printf("unknown operator %c\n", op);
        return 1;
    }
    return 0;
}
