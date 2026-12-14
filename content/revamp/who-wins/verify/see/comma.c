#include <stdio.h>

void show(int v) {
    printf("show got %d\n", v);
}

int main(void) {
    int a = 5, b = 10, c;
    int v[5];
    int i, j, t;

    c = (a++, b++, a + b);
    printf("a = %d, b = %d, c = %d\n", a, b, c);

    show((a++, b));
    printf("a = %d\n", a);

    for (i = 0; i < 5; i++)
        v[i] = i + 1;
    for (i = 0, j = 4; i < j; i++, j--) {
        t = v[i];
        v[i] = v[j];
        v[j] = t;
    }
    printf("%d %d %d %d %d\n", v[0], v[1], v[2], v[3], v[4]);
    return 0;
}
