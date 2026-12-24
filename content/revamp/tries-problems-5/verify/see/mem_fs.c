#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define NAMELEN 16    /* names: at most 15 letters */
#define MAXKIDS 16    /* entries in one directory */

/* a trie over path names: each edge is a whole name,
   children are kept sorted so ls is just a copy */
struct fsnode {
    char name[NAMELEN];
    int is_file;        /* 1: a file, 0: a dir */
    char *content;      /* files only */
    struct fsnode *kid[MAXKIDS];
    int nkids;
};

struct fsnode *fs_new(const char *name, int is_file)
{
    struct fsnode *t = malloc(sizeof *t);

    if (t == NULL)
        exit(1);
    strcpy(t->name, name);
    t->is_file = is_file;
    t->content = NULL;
    t->nkids = 0;
    return t;
}

/* the child of d called name, or NULL. *pos = its
   slot, or where it would go (binary search) */
static struct fsnode *find_kid(struct fsnode *d,
        const char *name, int *pos)
{
    int lo = 0, hi = d->nkids - 1, mid, c;

    while (lo <= hi) {
        mid = (lo + hi) / 2;
        c = strcmp(name, d->kid[mid]->name);
        if (c == 0) {
            *pos = mid;
            return d->kid[mid];
        }
        if (c < 0)
            hi = mid - 1;
        else
            lo = mid + 1;
    }
    *pos = lo;
    return NULL;
}

/* the child called name, made if missing: the slots
   after pos move right so the order stays sorted */
static struct fsnode *get_kid(struct fsnode *d,
        const char *name, int is_file)
{
    struct fsnode *k;
    int pos, i;

    k = find_kid(d, name, &pos);
    if (k != NULL)
        return k;
    k = fs_new(name, is_file);
    for (i = d->nkids; i > pos; i--)
        d->kid[i] = d->kid[i - 1];
    d->kid[pos] = k;
    d->nkids++;
    return k;
}

/* follow path name by name from the root. make = 1:
   create what is missing (the last name as a file
   when last_file). Returns the node, or NULL. */
static struct fsnode *walk(struct fsnode *root,
        const char *path, int make, int last_file)
{
    struct fsnode *cur = root;
    char name[NAMELEN];
    int i = 0, j, pos;

    while (path[i] == '/')
        i++;
    while (path[i] != '\0' && cur != NULL) {
        j = 0;
        while (path[i] != '\0' && path[i] != '/')
            name[j++] = path[i++];
        name[j] = '\0';
        while (path[i] == '/')
            i++;
        if (make)
            cur = get_kid(cur, name,
                    last_file && path[i] == '\0');
        else
            cur = find_kid(cur, name, &pos);
    }
    return cur;
}

void fs_mkdir(struct fsnode *root, const char *path)
{
    walk(root, path, 1, 0);
}

/* append text to the file at path (made if new) */
void fs_write(struct fsnode *root, const char *path,
              const char *text)
{
    struct fsnode *f = walk(root, path, 1, 1);
    size_t old = f->content ? strlen(f->content) : 0;

    f->content = realloc(f->content,
                         old + strlen(text) + 1);
    if (f->content == NULL)
        exit(1);
    strcpy(f->content + old, text);
}

const char *fs_read(struct fsnode *root,
                    const char *path)
{
    struct fsnode *f = walk(root, path, 0, 0);

    return f != NULL && f->content != NULL
        ? f->content : "";
}

/* the names in the directory at path, in order; a
   file lists just its own name. Returns how many. */
int fs_ls(struct fsnode *root, const char *path,
          const char *out[])
{
    struct fsnode *d = walk(root, path, 0, 0);
    int i;

    if (d == NULL)
        return 0;
    if (d->is_file) {
        out[0] = d->name;
        return 1;
    }
    for (i = 0; i < d->nkids; i++)
        out[i] = d->kid[i]->name;
    return d->nkids;
}

void fs_free(struct fsnode *t)
{
    int i;

    for (i = 0; i < t->nkids; i++)
        fs_free(t->kid[i]);
    free(t->content);
    free(t);
}

static void show_ls(struct fsnode *root,
                    const char *path)
{
    const char *names[MAXKIDS];
    int n = fs_ls(root, path, names), i;

    printf("ls %s:", path);
    for (i = 0; i < n; i++)
        printf(" %s", names[i]);
    printf("\n");
}

int main(void)
{
    struct fsnode *root = fs_new("", 0);

    fs_mkdir(root, "/home/riya");
    show_ls(root, "/");
    fs_write(root, "/home/riya/notes", "milk");
    show_ls(root, "/home/riya");
    fs_mkdir(root, "/home/arun");
    show_ls(root, "/home");
    fs_write(root, "/home/riya/notes", " eggs");
    printf("read /home/riya/notes: %s\n",
           fs_read(root, "/home/riya/notes"));
    show_ls(root, "/home/riya/notes");
    fs_write(root, "/home/riya/bills", "rent");
    show_ls(root, "/home/riya");
    fs_free(root);
    return 0;
}
