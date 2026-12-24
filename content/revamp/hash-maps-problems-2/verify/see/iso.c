#include <stdio.h>

/* 1 if each letter of s can be replaced by one fixed
   letter, never one for two letters, to give t. */
int isomorphic(const char s[],
               const char t[])
{
    int st[256], ts[256], i;
    for (i = 0; i < 256; i++)
        st[i] = ts[i] = -1;
    for (i = 0; s[i] && t[i]; i++) {
        int x = s[i] & 255, y = t[i] & 255;
        if (st[x] == -1 && ts[y] == -1) {
            st[x] = y;
            ts[y] = x;
        } else if (st[x] != y || ts[y] != x)
            return 0;
    }
    return s[i] == t[i];   /* ended together */
}

int main(void)
{
    printf("paper title: %d\n", isomorphic("paper", "title"));
    printf("badc baba: %d\n", isomorphic("badc", "baba"));
    return 0;
}
