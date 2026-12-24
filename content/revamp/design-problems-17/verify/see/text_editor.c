#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* The text left of the cursor is one stack
   (its top is the char just before the
   cursor); the text right of the cursor is
   a second stack (its top is the char just
   after the cursor). Every operation works
   at the two tops only, so no char in the
   rest of the text ever moves. */
typedef struct {
    char *left, *right;
    int nl, nr;        /* chars in each */
    int cap;           /* nl + nr <= cap */
    char show[11];     /* up to 10 chars */
} Editor;

void ed_init(Editor *e)
{
    e->left = e->right = NULL;
    e->nl = e->nr = e->cap = 0;
    e->show[0] = '\0';
}

/* make room for need chars in all */
static void grow(Editor *e, int need)
{
    size_t c;
    while (e->cap < need)
        e->cap = e->cap * 2 + 16;
    c = (size_t)e->cap;
    e->left = (char *)realloc(e->left, c);
    e->right = (char *)realloc(e->right, c);
    if (e->left == NULL || e->right == NULL)
        exit(1);
}

/* the up to 10 chars left of the cursor */
static const char *view(Editor *e)
{
    int n = e->nl < 10 ? e->nl : 10;
    if (n > 0)
        memcpy(e->show, e->left + e->nl - n,
               (size_t)n);
    e->show[n] = '\0';
    return e->show;
}

/* type text at the cursor */
void ed_add(Editor *e, const char *text)
{
    int i, n = (int)strlen(text);
    if (e->nl + e->nr + n > e->cap)
        grow(e, e->nl + e->nr + n);
    for (i = 0; i < n; i++)
        e->left[e->nl++] = text[i];
}

/* erase up to k chars left of the cursor;
   returns how many went */
int ed_delete(Editor *e, int k)
{
    if (k > e->nl)
        k = e->nl;
    e->nl -= k;
    return k;
}

/* move the cursor up to k chars left */
const char *ed_left(Editor *e, int k)
{
    while (k > 0 && e->nl > 0) {
        e->right[e->nr++] =
            e->left[--e->nl];
        k--;
    }
    return view(e);
}

/* move the cursor up to k chars right */
const char *ed_right(Editor *e, int k)
{
    while (k > 0 && e->nr > 0) {
        e->left[e->nl++] =
            e->right[--e->nr];
        k--;
    }
    return view(e);
}

void ed_free(Editor *e)
{
    free(e->left);
    free(e->right);
}

int main(void)
{
    Editor e;
    ed_init(&e);
    ed_add(&e, "hello");
    printf("left 2 -> \"%s\"\n", ed_left(&e, 2));
    ed_add(&e, "p");
    printf("right 1 -> \"%s\"\n", ed_right(&e, 1));
    printf("delete 3 -> %d\n", ed_delete(&e, 3));
    printf("right 5 -> \"%s\"\n", ed_right(&e, 5));
    ed_add(&e, "worldwide");
    printf("left 1 -> \"%s\"\n", ed_left(&e, 1));
    printf("delete 20 -> %d\n", ed_delete(&e, 20));
    printf("left 4 -> \"%s\"\n", ed_left(&e, 4));
    printf("right 1 -> \"%s\"\n", ed_right(&e, 1));
    ed_free(&e);
    return 0;
}
