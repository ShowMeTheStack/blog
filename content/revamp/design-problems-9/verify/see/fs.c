#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* A table from path to value with open
   addressing and linear probing (d27).
   Nothing is ever deleted, so there are no
   tombstones; the table doubles when it is
   half full, so probe runs stay short. */
typedef struct {
    char **key;          /* NULL = empty */
    int *val;
    int m, n;            /* slots, keys */
} FS;

void fs_init(FS *f)
{
    f->m = 8;
    f->n = 0;
    f->key = (char **)calloc((size_t)f->m,
                             sizeof(char *));
    f->val = (int *)malloc((size_t)f->m
                           * sizeof(int));
    if (f->key == NULL || f->val == NULL)
        exit(1);
}

/* hash of the first len chars of s */
static unsigned hash(const char *s, int len)
{
    unsigned h = 0;
    int i;
    for (i = 0; i < len; i++)
        h = h * 31 + (unsigned char)s[i];
    return h;
}

/* the slot holding the first len chars of
   path as a key, or the empty slot where
   that key would go */
static int probe(const FS *f, const char *path,
                 int len)
{
    int i = (int)(hash(path, len)
                  % (unsigned)f->m);
    while (f->key[i] != NULL
           && (strncmp(f->key[i], path, len)
               || f->key[i][len] != '\0'))
        i = (i + 1) % f->m;
    return i;
}

static void grow(FS *f)
{
    char **ok = f->key;
    int *ov = f->val, om = f->m, i, j;
    f->m = 2 * om;
    f->key = (char **)calloc((size_t)f->m,
                             sizeof(char *));
    f->val = (int *)malloc((size_t)f->m
                           * sizeof(int));
    if (f->key == NULL || f->val == NULL)
        exit(1);
    for (i = 0; i < om; i++)
        if (ok[i] != NULL) {
            j = probe(f, ok[i],
                      (int)strlen(ok[i]));
            f->key[j] = ok[i];
            f->val[j] = ov[i];
        }
    free(ok);
    free(ov);
}

/* "/a/b" can be made only if "/a" exists
   and "/a/b" does not; returns 1 or 0 */
int fs_create(FS *f, const char *path,
              int value)
{
    int len = (int)strlen(path), i, plen;
    i = probe(f, path, len);
    if (f->key[i] != NULL)
        return 0;        /* already there */
    plen = (int)(strrchr(path, '/') - path);
    if (plen > 0                /* not root */
        && f->key[probe(f, path, plen)] == NULL)
        return 0;        /* parent missing */
    if (2 * (f->n + 1) > f->m) {
        grow(f);
        i = probe(f, path, len);
    }
    f->key[i] = (char *)malloc((size_t)len + 1);
    if (f->key[i] == NULL)
        exit(1);
    strcpy(f->key[i], path);
    f->val[i] = value;
    f->n++;
    return 1;
}

/* the value of path, or -1 */
int fs_get(const FS *f, const char *path)
{
    int i = probe(f, path, (int)strlen(path));
    return f->key[i] != NULL ? f->val[i] : -1;
}

void fs_free(FS *f)
{
    int i;
    for (i = 0; i < f->m; i++)
        free(f->key[i]);
    free(f->key);
    free(f->val);
}

int main(void)
{
    FS f;
    fs_init(&f);
    printf("create /dsa 1 -> %d\n",
           fs_create(&f, "/dsa", 1));
    printf("create /dsa/arrays 2 -> %d\n",
           fs_create(&f, "/dsa/arrays", 2));
    printf("create /os/proc 3 -> %d\n",
           fs_create(&f, "/os/proc", 3));
    printf("create /dsa 5 -> %d\n",
           fs_create(&f, "/dsa", 5));
    printf("get /dsa/arrays -> %d\n",
           fs_get(&f, "/dsa/arrays"));
    printf("get /os -> %d\n", fs_get(&f, "/os"));
    printf("create /dsa/arrays/sort 4 -> %d\n",
           fs_create(&f, "/dsa/arrays/sort", 4));
    printf("create /os 6 -> %d\n",
           fs_create(&f, "/os", 6));
    printf("create /os/proc 3 -> %d\n",
           fs_create(&f, "/os/proc", 3));
    printf("get /dsa/arrays/sort -> %d\n",
           fs_get(&f, "/dsa/arrays/sort"));
    printf("get /os/proc -> %d\n",
           fs_get(&f, "/os/proc"));
    fs_free(&f);
    return 0;
}
