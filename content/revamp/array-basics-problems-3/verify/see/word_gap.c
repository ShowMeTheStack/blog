#include <stdio.h>
#include <string.h>

/* words[0..n-1], with repeats. w1 and w2 are different words that
   both occur. The smallest distance between a w1 and a w2. */
int word_gap(const char *words[], int n,
             const char *w1, const char *w2)
{
    int i, p1 = -1, p2 = -1, d, best = n;
    for (i = 0; i < n; i++) {
        if (strcmp(words[i], w1) == 0)
            p1 = i;
        else if (strcmp(words[i], w2) == 0)
            p2 = i;
        else
            continue;
        if (p1 >= 0 && p2 >= 0) {
            d = p1 > p2 ? p1 - p2 : p2 - p1;
            if (d < best)
                best = d;
        }
    }
    return best;
}

int main(void)
{
    const char *w[9] = {"cat", "dog", "owl", "owl", "fox",
                        "cat", "dog", "cat", "fox"};
    printf("dog to fox: %d\n", word_gap(w, 9, "dog", "fox"));
    return 0;
}
