/* vowel_runs.c: count the stretches of a word that hold only vowels and every one of the 5 vowels a e i o u. */
#include <stdio.h>
#include <string.h>

/* 0 to 4 for a e i o u, -1 for any other letter */
int vowel_index(char ch)
{
    switch (ch) {
    case 'a': return 0;
    case 'e': return 1;
    case 'i': return 2;
    case 'o': return 3;
    case 'u': return 4;
    default: return -1;
    }
}

int vowel_runs(const char *s)
{
    int n = (int)strlen(s), i, j, v;
    int kinds, count = 0, have[5];
    for (i = 0; i < n; i++) {           /* every start i */
        for (v = 0; v < 5; v++)
            have[v] = 0;
        kinds = 0;
        for (j = i; j < n; j++) {       /* extend the end j */
            v = vowel_index(s[j]);
            if (v < 0)
                break;                  /* a consonant ends every stretch from i */
            if (!have[v]) {
                have[v] = 1;
                kinds++;
            }
            if (kinds == 5)
                count++;                /* s[i..j] holds all 5 vowels */
        }
    }
    return count;
}

int main(void)
{
    const char *words[] = { "xaeiouueiaox", "aeiou", "aeioubaeiou", "india" };
    int i;
    for (i = 0; i < 4; i++)
        printf("%s -> %d\n", words[i], vowel_runs(words[i]));
    return 0;
}
