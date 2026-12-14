#include <stdio.h>

struct pair { char a; int b; };
enum color { RED, GREEN, BLUE };

int counter(void) { static int count = 0; return ++count; }

int main(void) {
    int arr[5] = {1, 2, 3};
    int *p = arr;
    char str[] = "Hello";
    struct point { int x, y; } pt;
    union { int i; unsigned char c; } u;
    int first, second;

    pt.y = 20;
    pt.x = 10;
    u.i = 1;

    printf("A %d %d %d\n", *(p + 2), p[3], arr[4]);
    printf("B %u %u %u\n", (unsigned)sizeof str, (unsigned)sizeof(str + 0),
           (unsigned)sizeof(struct pair));
    printf("C %d %d %d\n", pt.x, pt.y, BLUE);
    printf("D %d\n", u.c);
    first = counter();
    second = counter();
    printf("E %d %d\n", first, second);
    printf("F %s %c\n", str + 1, *str + 1);
    return 0;
}
