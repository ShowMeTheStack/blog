#include <stdio.h>

void count(void) {
    int calls_auto = 0;
    static int calls_static = 0;
    calls_auto++;
    calls_static++;
    printf("auto = %d, static = %d\n", calls_auto, calls_static);
}

int main(void) {
    int i;
    for (i = 0; i < 3; i++)
        count();
    return 0;
}
