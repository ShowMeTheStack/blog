#include <stdio.h>

void swap_copies(int a, int b) {
    int temp = a;
    a = b;
    b = temp;
}

void swap(int *a, int *b) {
    int temp = *a;
    *a = *b;
    *b = temp;
}

int main(void) {
    int num1 = 10, num2 = 20;
    swap_copies(num1, num2);
    printf("%d %d\n", num1, num2);
    swap(&num1, &num2);
    printf("%d %d\n", num1, num2);
    return 0;
}
