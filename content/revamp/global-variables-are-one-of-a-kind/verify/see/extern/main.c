#include <stdio.h>

extern int count;        /* a declaration: defined elsewhere */
void tick(void);         /* a function declaration is extern already */

int main(void) {
    tick();
    tick();
    count += 10;
    printf("count = %d\n", count);
    tick();
    printf("count = %d\n", count);
    return 0;
}
