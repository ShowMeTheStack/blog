#include <stdio.h>

int level = 1;           /* file scope, external linkage */

int main(void) {
    int level = 2;       /* block scope, no linkage: hides the global */
    printf("inner level = %d\n", level);
    {
        extern int level;    /* external linkage: the global again */
        level += 10;
        printf("extern level = %d\n", level);
    }
    printf("inner level = %d\n", level);
    return 0;
}
