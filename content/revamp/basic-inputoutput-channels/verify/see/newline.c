#include <stdio.h>

int main(void) {
    int age;
    char c;

    if (scanf("%d", &age) != 1)
        return 1;
    if (scanf("%c", &c) != 1)
        return 1;
    printf("age = %d, c has code %d\n", age, c);

    if (scanf(" %c", &c) != 1)
        return 1;
    printf("next read: c = '%c'\n", c);

    if (scanf("%d", &age) != 1)
        return 1;
    if (scanf(" %c", &c) != 1)
        return 1;
    printf("age = %d, c = '%c'\n", age, c);
    return 0;
}
