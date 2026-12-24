#include <stdio.h>
#include <string.h>

#define MAXE 40     /* distinct names in one bracket level */
#define MAXD 20     /* bracket depth, the outer level included */

/* one bracket level: a small table name -> count */
struct table {
    char name[MAXE][4];
    int cnt[MAXE];
    int n;
};

/* adds k atoms of name to the table (merges a known name) */
static void add(struct table *t, const char *name, int k)
{
    int i;
    for (i = 0; i < t->n; i++)
        if (strcmp(t->name[i], name) == 0) {
            t->cnt[i] += k;
            return;
        }
    strcpy(t->name[t->n], name);
    t->cnt[t->n] = k;
    t->n++;
}

/* the number written at s[*i]; 1 when no digit is there */
static int number(const char *s, int *i)
{
    int v = 0;
    if (s[*i] < '0' || s[*i] > '9')
        return 1;
    while (s[*i] >= '0' && s[*i] <= '9')
        v = v * 10 + (s[(*i)++] - '0');
    return v;
}

/* sorts the table by name and writes "name count name ...",
   the count left out when it is 1 */
static void write_out(struct table *t, char *out)
{
    int i, j, k, len = 0;
    char tn[4];
    for (i = 1; i < t->n; i++) {     /* insertion sort by name */
        strcpy(tn, t->name[i]);
        k = t->cnt[i];
        for (j = i; j > 0 && strcmp(t->name[j - 1], tn) > 0; j--) {
            strcpy(t->name[j], t->name[j - 1]);
            t->cnt[j] = t->cnt[j - 1];
        }
        strcpy(t->name[j], tn);
        t->cnt[j] = k;
    }
    out[0] = '\0';
    for (i = 0; i < t->n; i++) {
        len += sprintf(out + len, "%s", t->name[i]);
        if (t->cnt[i] > 1)
            len += sprintf(out + len, "%d", t->cnt[i]);
    }
}

/* s is a formula: names (a capital, then small letters), counts,
   and round brackets with a multiplier after them. Writes the
   total count of every name, names in alphabetical order. */
void count_atoms(const char *s, char *out)
{
    struct table st[MAXD];
    int top = 0, i = 0, j;
    st[0].n = 0;
    while (s[i] != '\0') {
        if (s[i] == '(') {
            top++;
            st[top].n = 0;
            i++;
        } else if (s[i] == ')') {
            int m;
            i++;
            m = number(s, &i);
            for (j = 0; j < st[top].n; j++)
                add(&st[top - 1], st[top].name[j],
                    st[top].cnt[j] * m);
            top--;
        } else {
            char name[4];
            int k = 0;
            name[k++] = s[i++];
            while (s[i] >= 'a' && s[i] <= 'z')
                name[k++] = s[i++];
            name[k] = '\0';
            add(&st[top], name, number(s, &i));
        }
    }
    write_out(&st[0], out);
}

int main(void)
{
    const char *s = "K(Al(OH)2)3";
    char out[256];
    count_atoms(s, out);
    printf("%s -> %s\n", s, out);
    return 0;
}
