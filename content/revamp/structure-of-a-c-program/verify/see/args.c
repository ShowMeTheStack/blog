#include <stdio.h>

int main(int argc, char *argv[]) {
    int i;
    printf("argc = %d\n", argc);
    for (i = 0; i < argc; i++)
        printf("argv[%d] = \"%s\"\n", i, argv[i]);
    if (argv[argc] == NULL)
        printf("argv[%d] is a null pointer\n", argc);
    return 0;
}
