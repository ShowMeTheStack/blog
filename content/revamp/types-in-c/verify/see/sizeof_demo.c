#include <stdio.h>

void show(int a[5]) {
    printf("in show: sizeof a = %lu\n", (unsigned long)sizeof a);
}

int main(void) {
    int a[5] = {1, 2, 3, 4, 5};
    int i = 1;
    size_t s = sizeof i++;

    printf("sizeof a = %lu, count = %lu\n",
           (unsigned long)sizeof a, (unsigned long)(sizeof a / sizeof a[0]));
    show(a);
    printf("s = %lu, i = %d\n", (unsigned long)s, i);
    printf("sizeof(5 + 3) = %lu, sizeof 2.0 * 3 = %lu\n",
           (unsigned long)sizeof(5 + 3), (unsigned long)(sizeof 2.0 * 3));
    printf("sizeof(char) = %lu, sizeof(int *) = %lu\n",
           (unsigned long)sizeof(char), (unsigned long)sizeof(int *));
    return 0;
}
