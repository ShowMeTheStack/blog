#include <stdio.h>
#include <string.h>

#define MAXP 20

/* Is s[0..len-1] a valid part: value 0 to 255, and no
   leading 0 unless the part is just "0"? */
static int part_ok(const char *s, int len)
{
    int v = 0, i;
    if (len > 1 && s[0] == '0')
        return 0;
    for (i = 0; i < len; i++)
        v = v * 10 + (s[i] - '0');
    return v <= 255;
}

/* Cuts the next part from s[pos..]. part parts are done
   and sit in cur[0..at-1], each with a dot after it. */
static void cut(const char *s, int n, int pos,
                int part, int at, char cur[],
                char out[][MAXP], int *cnt)
{
    int len, left = n - pos;
    if (part == 4) {
        if (left == 0) {
            cur[at - 1] = '\0';
            strcpy(out[*cnt], cur);
            (*cnt)++;
        }
        return;
    }
    if (left < 4 - part || left > 3 * (4 - part))
        return;
    for (len = 1; len <= 3 && len <= left; len++) {
        if (!part_ok(s + pos, len))
            break;
        memcpy(cur + at, s + pos, len);
        cur[at + len] = '.';
        cut(s, n, pos + len, part + 1, at + len + 1,
            cur, out, cnt);
    }
}

/* Stores every way to put 3 dots into the digit string
   s (1 to 12 digits) so that all 4 parts are valid, in
   dictionary order. Returns how many ways there are. */
int ip_splits(const char *s, char out[][MAXP])
{
    char cur[MAXP];
    int cnt = 0;
    cut(s, (int)strlen(s), 0, 0, 0, cur, out, &cnt);
    return cnt;
}

int main(void)
{
    char out[32][MAXP];
    int cnt = ip_splits("10203040", out), r;
    for (r = 0; r < cnt; r++)
        printf("%s\n", out[r]);
    printf("%d addresses\n", cnt);
    return 0;
}
