#include <stdio.h>

#define SIDE 6  /* replaced by 6 before compilation */

int square(int n) {
    return n * n;
}

int main(int argc, char *argv[]) {
    (void)argv;  /* argv is not used */
    printf("%d %d\n", square(SIDE), square(argc));
    return 0;
}
