#include <stdio.h>
#include <stdlib.h>

int main(void) {
    int mode = _IOLBF;                       /* try _IOFBF and _IONBF too */
    if (setvbuf(stdout, NULL, mode, BUFSIZ) != 0)
        return 1;

    printf("one\n");
    printf("two, no newline");
    abort();                   /* ends at once, without flushing */
}
