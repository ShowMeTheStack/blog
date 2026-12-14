#include <stdio.h>

int f(int n) {
    static int calls = 0;
    calls++;
    if (n <= 1)
        return calls;
    return f(n - 1);
}

int main(void) {
    int first = f(3);
    int second = f(3);
    printf("%d %d\n", first, second);
    return 0;
}
