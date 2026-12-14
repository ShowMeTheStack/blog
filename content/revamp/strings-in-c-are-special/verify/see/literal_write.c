#include <stdio.h>

int main(void) {
    char copy[] = "Hello";
    char *lit = "Hello";

    copy[0] = 'J';
    printf("%s\n", copy);
    lit[0] = 'J';            /* undefined behaviour */
    printf("%s\n", lit);
    return 0;
}
