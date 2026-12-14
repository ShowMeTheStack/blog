#include <stdio.h>

int main(void) {
    int choice;
    if (scanf("%d", &choice) != 1)
        return 1;
    switch (choice) {
    case 1:
        printf("option 1\n");
        /* fall through */
    case 2:
        printf("option 2\n");
        /* fall through */
    case 3:
        printf("option 3\n");
        /* fall through */
    default:
        printf("default\n");
    }
    return 0;
}
