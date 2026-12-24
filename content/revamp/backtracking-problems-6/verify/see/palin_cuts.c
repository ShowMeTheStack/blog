#include <stdio.h>
#include <string.h>

#define MAXP 40

/* Does s[lo..hi] read the same backwards? */
static int is_pal(const char *s, int lo, int hi)
{
    while (lo < hi)
        if (s[lo++] != s[hi--])
            return 0;
    return 1;
}

/* Chooses the next piece s[pos..end], which must be a
   palindrome, then cuts the rest. cur holds the pieces
   so far, each with a space after it; at is its length. */
static void cut(const char *s, int n, int pos,
                int at, char cur[],
                char out[][MAXP], int *cnt)
{
    int end;
    if (pos == n) {
        cur[at ? at - 1 : 0] = '\0';
        strcpy(out[*cnt], cur);
        (*cnt)++;
        return;
    }
    for (end = pos; end < n; end++) {
        if (!is_pal(s, pos, end))
            continue;
        memcpy(cur + at, s + pos, end - pos + 1);
        cur[at + end - pos + 1] = ' ';
        cut(s, n, end + 1, at + end - pos + 2,
            cur, out, cnt);
    }
}

/* Stores every way to cut s (1 to 16 small letters) into
   pieces that all read the same backwards, the pieces
   separated by a space, in dictionary order. Returns how
   many ways there are. */
int palin_cuts(const char *s, char out[][MAXP])
{
    char cur[MAXP];
    int cnt = 0;
    cut(s, (int)strlen(s), 0, 0, cur, out, &cnt);
    return cnt;
}

int main(void)
{
    char out[64][MAXP];
    int cnt = palin_cuts("aabaa", out), r;
    for (r = 0; r < cnt; r++)
        printf("%s\n", out[r]);
    printf("%d ways\n", cnt);
    return 0;
}
