#include <stdio.h>
#include <string.h>

#define D 10   /* base: the text is a string of decimal digits */
#define Q 13   /* modulus, a prime */

void rabin_karp(const char *t, const char *p) {
    int n = (int)strlen(t), m = (int)strlen(p);
    int h = 1;                               /* D^(m-1) mod Q */
    int hp = 0, ht = 0;                      /* hashes of p and of t[0..m-1] */
    int i, s;
    for (i = 1; i < m; i++)
        h = h * D % Q;
    for (i = 0; i < m; i++) {
        hp = (hp * D + (p[i] - '0')) % Q;
        ht = (ht * D + (t[i] - '0')) % Q;
    }
    for (s = 0; s <= n - m; s++) {
        if (ht == hp)
            printf("shift %d: hash %d, %s\n", s, ht,
                   strncmp(t + s, p, m) == 0 ? "match" : "spurious hit");
        if (s < n - m) {                     /* roll: drop t[s], add t[s+m] */
            ht = (ht + Q - (t[s] - '0') * h % Q) % Q;
            ht = (ht * D + (t[s + m] - '0')) % Q;
        }
    }
}

int main(void) {
    const char *t = "314159265358", *p = "592";
    printf("pattern %s, text %s, q = %d\n", p, t, Q);
    rabin_karp(t, p);
    return 0;
}
