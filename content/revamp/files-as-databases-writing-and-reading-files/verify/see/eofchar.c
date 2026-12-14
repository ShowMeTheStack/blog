#include <stdio.h>

int main(void)
{
    FILE *f;
    char c;                      /* the bug */
    int ch;                      /* the fix */
    int n;

    f = fopen("bytes.bin", "wb");
    if (f == NULL) return 1;
    fputc('A', f); fputc(0xFF, f); fputc('B', f);
    fclose(f);

    f = fopen("bytes.bin", "rb");
    if (f == NULL) return 1;
    n = 0;
    while ((c = fgetc(f)) != EOF && n < 10)
        n++;
    printf("char loop: %d bytes\n", n);

    rewind(f);
    n = 0;
    while ((ch = fgetc(f)) != EOF)
        n++;
    printf("int loop:  %d bytes\n", n);
    fclose(f);
    return 0;
}
