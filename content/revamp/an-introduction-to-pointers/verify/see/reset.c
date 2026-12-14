#include <stdio.h>

void reset(int *p) { p = NULL; }
void reset2(int **pp) { *pp = NULL; }

int main(void) {
    int x = 42;
    int *p = &x;
    int **pp = &p;
    int *q;
    printf("*pp == p: %d, **pp: %d\n",
           *pp == p, **pp);
    **pp = 43;
    printf("x = %d\n", x);

    q = &x;
    reset(q);
    printf("reset(q):   q == &x is %d\n",
           q == &x);
    reset2(&q);
    printf("reset2(&q): q == NULL is %d\n",
           q == NULL);
    return 0;
}
