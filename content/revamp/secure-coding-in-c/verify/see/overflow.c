#include <stdio.h>
#include <string.h>

void greet(const char *name) {
    char buf[16];
    strcpy(buf, name);              /* no size check */
    printf("Hello, %s!\n", buf);
}

int main(void) {
    greet("Ada");
    greet("A name that is much too long for sixteen bytes");
    printf("greet returned normally\n");
    return 0;
}
