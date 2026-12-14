#include <stdio.h>

int show(int v) {
    printf("evaluating %d\n", v);
    return v;
}

int sub(int a, int b) {
    return a - b;
}

int main(void) {
    int r = sub(show(10), show(3));
    printf("r = %d\n", r);
    return 0;
}
