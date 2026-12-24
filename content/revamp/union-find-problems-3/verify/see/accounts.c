/* accounts.c: merge the records that share an email address. Union-find over the records,
   one sort to find equal emails, one sort to print each person's emails in order. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAXR 1000                       /* records */
#define MAXW 6                          /* a record: name, up to 4 emails, then a null pointer */
#define MAXE (MAXR * (MAXW - 2))        /* emails in all */

struct item {
    const char *email;
    int rec;                            /* the record it came from; later its leader */
};

static int parent[MAXR];                /* parent[x] == x marks the leader of a group */
static int size[MAXR];                  /* group size, valid at the leader */
static struct item items[MAXE];

static int find(int x)                  /* the leader of x's group, halving the path on the way */
{
    while (parent[x] != x) {
        parent[x] = parent[parent[x]];
        x = parent[x];
    }
    return x;
}

static int unite(int a, int b)          /* 1 if two groups were joined, 0 if already together */
{
    int ra = find(a), rb = find(b), t;
    if (ra == rb)
        return 0;
    if (size[ra] < size[rb]) {
        t = ra;
        ra = rb;
        rb = t;
    }
    parent[rb] = ra;
    size[ra] += size[rb];
    return 1;
}

static int by_email(const void *p, const void *q)
{
    const struct item *a = p, *b = q;
    return strcmp(a->email, b->email);
}

static int by_group(const void *p, const void *q)   /* leader first, then the email */
{
    const struct item *a = p, *b = q;
    if (a->rec != b->rec)
        return a->rec - b->rec;
    return strcmp(a->email, b->email);
}

/* rec[i][0] is the name on record i, rec[i][1], rec[i][2], ... its emails, then a null
   pointer. Two records belong to one person when they share an email. Writes one line per
   person into out: "name: email email ...", emails sorted, each once. Returns the number
   of persons. */
int merge_accounts(const char *rec[][MAXW], int n, char *out)
{
    int i, j, k = 0, persons = 0;
    for (i = 0; i < n; i++) {
        parent[i] = i;
        size[i] = 1;
    }
    for (i = 0; i < n; i++)
        for (j = 1; rec[i][j] != 0; j++) {
            items[k].email = rec[i][j];
            items[k].rec = i;
            k++;
        }
    qsort(items, (size_t)k, sizeof items[0], by_email);
    for (i = 1; i < k; i++)             /* equal emails are now neighbours */
        if (strcmp(items[i - 1].email, items[i].email) == 0)
            unite(items[i - 1].rec, items[i].rec);
    for (i = 0; i < k; i++)
        items[i].rec = find(items[i].rec);
    qsort(items, (size_t)k, sizeof items[0], by_group);
    for (i = 0; i < k; i++) {
        if (i == 0 || items[i].rec != items[i - 1].rec) {
            out += sprintf(out, "%s%s:", i ? "\n" : "", rec[items[i].rec][0]);
            persons++;
        } else if (strcmp(items[i].email, items[i - 1].email) == 0)
            continue;                   /* the same email from two records */
        out += sprintf(out, " %s", items[i].email);
    }
    sprintf(out, "\n");
    return persons;
}

int main(void)
{
    const char *rec[4][MAXW] = {
        {"Asha", "asha@m.in", "asha1@m.in", 0},
        {"Ravi", "ravi@m.in", 0},
        {"Asha", "asha2@m.in", "asha@m.in", 0},
        {"Asha", "asha9@m.in", 0}
    };
    char out[400];
    int persons = merge_accounts(rec, 4, out);
    printf("%s%d person(s)\n", out, persons);
    return 0;
}
