#include <stdio.h>
#include <string.h>

#define MAXS 32        /* longest string + 1 */
#define MAXR 2000      /* most results kept */

/* One scan. l is how many ( are still open at the end,
   r is how many ) arrive when nothing is open. Exactly
   these must go: no fewer, and never more. */
static void surplus(const char *s, int *l, int *r)
{
    int i;
    *l = *r = 0;
    for (i = 0; s[i]; i++) {
        if (s[i] == '(')
            (*l)++;
        else if (s[i] == ')') {
            if (*l > 0)
                (*l)--;
            else
                (*r)++;
        }
    }
}

/* Decides character i of s: remove it, or keep it.
   l and r: brackets of each kind still to remove.
   open: kept ( that are not closed yet.
   gone: 1 when s[i - 1] was removed.
   buf[0..len) holds the characters kept so far. */
static void go(const char *s, int i, int l, int r,
               int open, int gone, char *buf,
               int len, char out[][MAXS], int *cnt)
{
    char c = s[i];
    if (c == '\0') {
        if (l == 0 && r == 0 && open == 0
            && *cnt < MAXR) {
            buf[len] = '\0';
            strcpy(out[*cnt], buf);
            (*cnt)++;
        }
        return;
    }
    if (c == '(' && l > 0
        && (i == 0 || s[i - 1] != c || gone))
        go(s, i + 1, l - 1, r, open, 1,
           buf, len, out, cnt);
    if (c == ')' && r > 0
        && (i == 0 || s[i - 1] != c || gone))
        go(s, i + 1, l, r - 1, open, 1,
           buf, len, out, cnt);
    buf[len] = c;
    if (c == '(')
        go(s, i + 1, l, r, open + 1, 0,
           buf, len + 1, out, cnt);
    else if (c == ')') {
        if (open > 0)
            go(s, i + 1, l, r, open - 1, 0,
               buf, len + 1, out, cnt);
    } else
        go(s, i + 1, l, r, open, 0,
           buf, len + 1, out, cnt);
}

/* Every different string made from s by removing the
   fewest brackets so that the brackets match. Returns
   how many there are; they are stored in out. */
int fewest_removals(const char *s, char out[][MAXS])
{
    char buf[MAXS];
    int l, r, cnt = 0;
    surplus(s, &l, &r);
    go(s, 0, l, r, 0, 0, buf, 0, out, &cnt);
    return cnt;
}

int main(void)
{
    static char out[MAXR][MAXS];
    const char *s = "(a)())";
    int cnt = fewest_removals(s, out), k;
    printf("input: %s\n", s);
    for (k = 0; k < cnt; k++)
        printf("%s\n", out[k]);
    printf("%d results\n", cnt);
    return 0;
}
