#include <stdio.h>
#include <string.h>

static int is_vowel(char c)
{
    return c == 'a' || c == 'e' || c == 'i'
        || c == 'o' || c == 'u';
}

/* P[i] = how many of the first i words start AND end
   with a vowel. P[0] = 0. P has n + 1 slots. */
void vr_build(const char *w[], int n, int P[])
{
    int i;
    P[0] = 0;
    for (i = 0; i < n; i++) {
        int last = (int)strlen(w[i]) - 1;
        int ok = is_vowel(w[i][0])
              && is_vowel(w[i][last]);
        P[i + 1] = P[i] + ok;
    }
}

/* Such words among w[l..r], both ends included. */
int vr_query(const int P[], int l, int r)
{
    return P[r + 1] - P[l];
}

int main(void)
{
    const char *w[8] = {"apple", "tree", "idea", "sky",
                        "echo", "noon", "a", "area"};
    int P[9];
    int q[3][2] = {{0, 2}, {1, 3}, {4, 7}};
    int i, t;

    vr_build(w, 8, P);
    for (i = 0; i <= 8; i++)
        printf("%d%c", P[i], i < 8 ? ' ' : '\n');
    for (t = 0; t < 3; t++)
        printf("words %d..%d: %d\n", q[t][0], q[t][1],
               vr_query(P, q[t][0], q[t][1]));
    return 0;
}
