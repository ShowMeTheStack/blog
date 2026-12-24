#include <stdio.h>
#include <string.h>

/* 1 if exactly one edit (insert one character,
   delete one, or replace one) turns s into t.
   Equal strings give 0: that is 0 edits. */
int one_edit(const char s[], const char t[])
{
    int n = (int)strlen(s);
    int m = (int)strlen(t);
    int i = 0, j = 0;
    if (n - m > 1 || m - n > 1)
        return 0;
    while (i < n && j < m && s[i] == t[j]) {
        i++;
        j++;
    }
    if (i == n && j == m)
        return 0;         /* equal */
    if (n > m)
        i++;              /* delete s[i] */
    else if (m > n)
        j++;              /* insert t[j] */
    else {
        i++;              /* replace s[i] */
        j++;
    }
    while (i < n && j < m && s[i] == t[j]) {
        i++;
        j++;
    }
    return i == n && j == m;
}

int main(void)
{
    const char *s = "banana", *t = "banna";
    printf("%s and %s: %s\n", s, t,
           one_edit(s, t) ? "yes" : "no");
    return 0;
}
