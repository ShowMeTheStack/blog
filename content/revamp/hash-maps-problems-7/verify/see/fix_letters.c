#include <stdio.h>

/* s and t have the same length and small letters only.
   One step replaces 1 letter of t by any letter. Returns
   the fewest steps after which t is a rearrangement of
   s. cnt[x] = how many more x s has than t. */
int fix_letters(const char s[], const char t[])
{
    int cnt[26] = {0}, i, steps = 0;
    for (i = 0; s[i] != '\0'; i++) {
        cnt[s[i] - 'a']++;
        cnt[t[i] - 'a']--;
    }
    for (i = 0; i < 26; i++)
        if (cnt[i] > 0)
            steps += cnt[i];
    return steps;
}

int main(void)
{
    printf("papaya from banana: %d\n",
           fix_letters("papaya", "banana"));
    printf("listen from silent: %d\n",
           fix_letters("listen", "silent"));
    return 0;
}
