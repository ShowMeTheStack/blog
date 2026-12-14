#include <stdio.h>

int calls;               /* no initializer: starts at 0 */
int limit = 3;

void visit(void) {
    calls++;
    if (calls > limit)
        printf("visit %d is over the limit\n", calls);
}

int main(void) {
    int i;
    printf("calls = %d, limit = %d\n", calls, limit);
    for (i = 0; i < 4; i++)
        visit();
    printf("calls = %d\n", calls);
    return 0;
}
