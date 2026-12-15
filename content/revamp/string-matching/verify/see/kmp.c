#include <stdio.h>
#include <string.h>

/* pi[i] = length of the longest proper prefix of p[0..i] that is also its suffix */
void prefix_function(const char *p, int m, int pi[]) {
    int k = 0, i;
    pi[0] = 0;
    for (i = 1; i < m; i++) {
        while (k > 0 && p[i] != p[k])
            k = pi[k - 1];                   /* fall back to a shorter border */
        if (p[i] == p[k])
            k++;
        pi[i] = k;
    }
}

void kmp_search(const char *t, const char *p, const int pi[]) {
    int n = (int)strlen(t), m = (int)strlen(p);
    int k = 0, i;                            /* k: characters of p matched so far */
    for (i = 0; i < n; i++) {
        while (k > 0 && t[i] != p[k])
            k = pi[k - 1];
        if (t[i] == p[k])
            k++;
        if (k == m) {
            printf("  match at shift %d\n", i - m + 1);
            k = pi[k - 1];                   /* keep going: matches may overlap */
        }
    }
}

int main(void) {
    const char *p = "aabaaab";
    const char *t[2];
    int m = (int)strlen(p), pi[16], i, j;
    t[0] = "aabaabaaab";
    t[1] = "aabaaabaaab";
    prefix_function(p, m, pi);
    printf("pi:");
    for (i = 0; i < m; i++)
        printf(" %d", pi[i]);
    printf("\n");
    for (j = 0; j < 2; j++) {
        printf("text %s\n", t[j]);
        kmp_search(t[j], p, pi);
    }
    return 0;
}
