#include <stdio.h>

#define MAXD 1500   /* a path of up to 3000 characters has at most 1500 names */

/* path is an absolute Unix style path: names separated by slashes, where
   "." means the current folder, ".." means one folder up (at the root it
   stays at the root) and several slashes in a row count as one. Writes
   the shortest form into out: one slash before every name, no . or ..,
   and no slash at the end unless the result is the root "/". Returns
   the length of out. The names kept so far live in out itself; st[k] is
   where the k-th kept name starts, so ".." cuts out back to there. */
static int next_name(const char *path, int *i, int *start)
{
    while (path[*i] == '/')
        (*i)++;
    *start = *i;
    while (path[*i] != '\0' && path[*i] != '/')
        (*i)++;
    return *i - *start;
}

int simplify_path(const char *path, char out[])
{
    int st[MAXD];
    int top = 0, i = 0, n = 0, j, start, l;
    while ((l = next_name(path, &i, &start)) > 0) {
        if (l == 1 && path[start] == '.')
            continue;
        if (l == 2 && path[start] == '.'
                   && path[start + 1] == '.') {
            if (top > 0)
                n = st[--top];
            continue;
        }
        st[top++] = n;
        out[n++] = '/';
        for (j = 0; j < l; j++)
            out[n++] = path[start + j];
    }
    if (n == 0)
        out[n++] = '/';
    out[n] = '\0';
    return n;
}

int main(void)
{
    char out[100];
    simplify_path("/home//user/./docs/../pics/", out);
    printf("%s\n", out);
    return 0;
}
