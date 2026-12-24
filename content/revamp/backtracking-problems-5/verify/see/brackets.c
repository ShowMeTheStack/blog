#include <stdio.h>
#include <string.h>

#define MAXP 24

/* Writes brackets into place pos of cur. open and close count
   how many ( and ) are already written. */
static void build(int n, int open, int close,
                  int pos, char cur[],
                  char out[][MAXP], int *cnt)
{
    if (pos == 2 * n) {
        cur[pos] = '\0';
        strcpy(out[*cnt], cur);
        (*cnt)++;
        return;
    }
    if (open < n) {
        cur[pos] = '(';
        build(n, open + 1, close, pos + 1,
              cur, out, cnt);
    }
    if (close < open) {
        cur[pos] = ')';
        build(n, open, close + 1, pos + 1,
              cur, out, cnt);
    }
}

/* Stores every well formed string with n pairs of
   brackets, in dictionary order ( comes before ).
   Returns how many strings there are. */
int brackets(int n, char out[][MAXP])
{
    char cur[MAXP];
    int cnt = 0;
    build(n, 0, 0, 0, cur, out, &cnt);
    return cnt;
}

int main(void)
{
    char out[16][MAXP];
    int cnt = brackets(3, out), r;
    for (r = 0; r < cnt; r++)
        printf("%s\n", out[r]);
    printf("%d strings\n", cnt);
    return 0;
}
