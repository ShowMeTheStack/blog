#include <stdio.h>

/* Copies src into dst, which has room for size chars.
   Returns 0 if all of src fit, -1 if it was cut short. */
int copy_bounded(char *dst, unsigned long size, const char *src) {
    unsigned long i = 0;
    if (size == 0)
        return -1;
    while (src[i] != '\0' && i < size - 1) {
        dst[i] = src[i];
        i++;
    }
    dst[i] = '\0';
    return src[i] == '\0' ? 0 : -1;
}

int main(void) {
    char name[8];
    int r = copy_bounded(name, sizeof name, "Ada");
    printf("%2d [%s]\n", r, name);
    r = copy_bounded(name, sizeof name, "Ada Lovelace");
    printf("%2d [%s]\n", r, name);
    return 0;
}
