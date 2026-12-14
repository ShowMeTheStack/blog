#include <stdio.h>

int say(int v) {
    printf("  evaluated %d\n", v);
    return v;
}

int main(void) {
    int x = 0, y = 10;

    if (x != 0 && y / x > 1)
        printf("y / x is more than 1\n");
    else
        printf("x is 0, so y / x never ran\n");

    printf("say(0) && say(7):\n");
    printf("  result %d\n", say(0) && say(7));
    printf("say(5) || say(7):\n");
    printf("  result %d\n", say(5) || say(7));
    printf("say(5) && say(7):\n");
    printf("  result %d\n", say(5) && say(7));
    return 0;
}
