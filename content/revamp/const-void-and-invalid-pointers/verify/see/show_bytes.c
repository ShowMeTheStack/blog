#include <stdio.h>

struct Point { int x, y; };

static void show_bytes(const void *p, size_t n)
{
    const unsigned char *b = p;
    size_t i;
    for (i = 0; i < n; i++)
        printf("%02x ", b[i]);
    printf("\n");
}

int main(void)
{
    int n = 10;
    struct Point pt;
    pt.x = 10;
    pt.y = 20;
    show_bytes(&n, sizeof n);
    show_bytes(&pt, sizeof pt);
    return 0;
}
