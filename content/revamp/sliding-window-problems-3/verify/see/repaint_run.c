#include <stdio.h>

/* s has only the letters A to Z. Length of the longest run of s that becomes
   a single letter after at most k letters of the run are replaced. */
int repaint_run(const char *s, int k)
{
    int count[26] = {0};
    int left = 0, right, maxf = 0, best = 0, c;
    for (right = 0; s[right] != '\0'; right++) {
        c = s[right] - 'A';
        count[c]++;
        if (count[c] > maxf)
            maxf = count[c];
        if (right - left + 1 - maxf > k) {
            count[s[left] - 'A']--;
            left++;
        }
        if (right - left + 1 > best)
            best = right - left + 1;
    }
    return best;
}

int main(void)
{
    printf("longest run %d\n", repaint_run("AABABBAC", 2));
    return 0;
}
