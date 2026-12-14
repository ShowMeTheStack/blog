#include <stdio.h>

int main(void) {
    int n;
    if (scanf("%d", &n) != 1)
        return 1;
    switch (n) {
    default:
        printf("other\n");
        /* fall through */
    case 1:
        printf("one\n");
        break;
    case 2:
        printf("two\n");
    }
    return 0;
}
