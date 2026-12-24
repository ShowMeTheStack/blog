/* cookies.c: give each child at most one cookie; make as many children content as possible. */
#include <stdio.h>
#include <stdlib.h>

static int cmp_int(const void *p, const void *q)
{
    int a = *(const int *)p, b = *(const int *)q;
    return (a > b) - (a < b);
}

/* g[i]: greed of child i (the smallest cookie
   that makes it happy), s[j]: size of cookie j.
   Sorts both arrays. Returns how many children
   can be content at most. */
int content_children(int g[], int ng,
                     int s[], int ns)
{
    int child = 0, cookie = 0;
    qsort(g, ng, sizeof g[0], cmp_int);
    qsort(s, ns, sizeof s[0], cmp_int);
    while (child < ng && cookie < ns) {
        if (s[cookie] >= g[child])
            child++;    /* it fits this child */
        cookie++;       /* used, or useless */
    }
    return child;
}

int main(void)
{
    int g[] = {5, 2, 7, 3}, s[] = {3, 6, 2, 2};
    printf("content children: %d\n", content_children(g, 4, s, 4));
    return 0;
}
