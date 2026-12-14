#include <stdio.h>

static int *saved, *scratch;

static void remember(void)
{
    int local = 42;
    saved = &local;
}

static void other(void)
{
    int junk = 7;
    scratch = &junk;
}

int main(int argc, char **argv)
{
    (void)argv;
    remember();
    if (argc > 1)
        other();
    printf("*saved = %d\n", *saved);
    return 0;
}
