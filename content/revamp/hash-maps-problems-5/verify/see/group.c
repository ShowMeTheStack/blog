#include <stdio.h>
#include <string.h>

#define M 128  /* table size, n < M */
#define L 12  /* at most 11 letters */
static char sig[M][L];  /* signature in a slot */
static int used[M], grp[M];  /* taken, group number */

/* a string hash: h = h * 33 + c for each letter */
static int slot(const char *x)
{
    unsigned h = 5381;
    while (*x)
        h = h * 33 + (unsigned char)*x++;
    return (int)(h % M);
}

/* the slot of signature x, or the empty slot */
static int find(const char *x)
{
    int h = slot(x);
    while (used[h] &&
           strcmp(sig[h], x) != 0)
        h = (h + 1) % M;
    return h;
}

/* the letters of w in alphabetical order */
static void signature(const char *w,
                      char s[])
{
    int cnt[26] = {0}, c, k = 0;
    for (; *w; w++)
        cnt[*w - 'a']++;
    for (c = 0; c < 26; c++)
        while (cnt[c]-- > 0)
            s[k++] = (char)('a' + c);
    s[k] = '\0';
}

/* Words are lower case letters. Anagrams get the same
   number in gid[]; groups are numbered 0, 1, 2 ... by
   first appearance. Returns the number of groups. */
int group_words(const char *w[], int n,
                   int gid[])
{
    char s[L];
    int i, h, groups = 0;
    for (h = 0; h < M; h++)
        used[h] = 0;
    for (i = 0; i < n; i++) {
        signature(w[i], s);
        h = find(s);
        if (!used[h]) {
            used[h] = 1;
            strcpy(sig[h], s);
            grp[h] = groups++;
        }
        gid[i] = grp[h];
    }
    return groups;
}

int main(void)
{
    const char *w[] = {"stone", "notes", "bat", "onset", "tab", "cat"};
    int gid[6], g, i, groups = group_words(w, 6, gid);
    printf("%d groups\n", groups);
    for (g = 0; g < groups; g++) {
        for (i = 0; i < 6; i++)
            if (gid[i] == g)
                printf("%s ", w[i]);
        printf("\n");
    }
    return 0;
}
