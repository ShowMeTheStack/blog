#include <stdio.h>

int multiply(int m, int n);
int add_and_double(int a, int b);

int main(void) {
    int x = 3;
    int y = 4;
    int result = add_and_double(x, y);
    printf("Result: %d\n", result);
    return 0;
}

int add_and_double(int a, int b) {
    int sum = a + b;
    int doubled = multiply(sum, 2);
    return doubled;
}

int multiply(int m, int n) {
    int product = m * n;
    return product;
}
