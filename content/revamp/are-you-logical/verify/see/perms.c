#include <stdio.h>

void show(unsigned mode) {
    const char letters[] = "rwxrwxrwx";
    int i;
    for (i = 0; i < 9; i++) {
        if (mode & (1u << (8 - i)))
            putchar(letters[i]);
        else
            putchar('-');
    }
    printf("  %03o\n", mode);
}

int main(void) {
    unsigned mode = 0754;
    show(mode);
    mode |= 0020;          /* set group write */
    show(mode);
    mode &= ~0004u;        /* clear others read */
    show(mode);
    mode ^= 0100;          /* toggle owner execute */
    show(mode);
    if ((mode & 0200) != 0)
        printf("owner may write\n");
    printf("group bits: %o\n", (mode >> 3) & 07);
    return 0;
}
