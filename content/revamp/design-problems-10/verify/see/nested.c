#include <stdio.h>
#include <stdlib.h>

/* A nested list: an element is either an
   integer or a list of elements. */
typedef struct NL {
    int is_int, val;
    struct NL **item;    /* when a list */
    int n;
} NL;

/* The iterator keeps a stack of frames:
   (which list, how far into it). hasNext
   digs down to the next integer, popping
   finished lists and pushing lists it
   enters; next just returns it. */
typedef struct {
    const NL *list;
    int i;
} Frame;

typedef struct {
    Frame *st;
    int top, cap;
} Iter;

static void push(Iter *it, const NL *list)
{
    if (it->top == it->cap) {
        it->cap = it->cap ? 2 * it->cap : 8;
        it->st = (Frame *)realloc(it->st,
            (size_t)it->cap * sizeof(Frame));
        if (it->st == NULL)
            exit(1);
    }
    it->st[it->top].list = list;
    it->st[it->top].i = 0;
    it->top++;
}

void it_init(Iter *it, const NL *root)
{
    it->st = NULL;
    it->top = 0;
    it->cap = 0;
    push(it, root);
}

/* 1 when an integer is waiting on top */
int it_has_next(Iter *it)
{
    Frame *f;
    const NL *x;
    while (it->top > 0) {
        f = &it->st[it->top - 1];
        if (f->i == f->list->n) {
            it->top--;       /* list is done */
            continue;
        }
        x = f->list->item[f->i];
        if (x->is_int)
            return 1;
        f->i++;              /* enter the list */
        push(it, x);
    }
    return 0;
}

/* call only after it_has_next said 1 */
int it_next(Iter *it)
{
    Frame *f = &it->st[it->top - 1];
    return f->list->item[f->i++]->val;
}

void it_free(Iter *it)
{
    free(it->st);
}

/* ---- a nested list from text ---- */

static NL *nl_new(void)
{
    NL *x = (NL *)calloc(1, sizeof(NL));
    if (x == NULL)
        exit(1);
    return x;
}

static void nl_add(NL *list, NL *x)
{
    list->item = (NL **)realloc(list->item,
        (size_t)(list->n + 1) * sizeof(NL *));
    if (list->item == NULL)
        exit(1);
    list->item[list->n++] = x;
}

/* one element at *s; *s moves past it */
NL *nl_parse(const char **s)
{
    NL *x = nl_new();
    int neg = 0;
    if (**s == '[') {
        (*s)++;
        while (**s != ']') {
            if (**s == ',')
                (*s)++;
            nl_add(x, nl_parse(s));
        }
        (*s)++;
        return x;
    }
    x->is_int = 1;
    if (**s == '-') {
        neg = 1;
        (*s)++;
    }
    while (**s >= '0' && **s <= '9')
        x->val = x->val * 10 + (*(*s)++ - '0');
    if (neg)
        x->val = -x->val;
    return x;
}

void nl_free(NL *x)
{
    int i;
    for (i = 0; i < x->n; i++)
        nl_free(x->item[i]);
    free(x->item);
    free(x);
}

int main(void)
{
    const char *text = "[1,[4,[6]],[],[[]],2]";
    NL *root = nl_parse(&text);
    Iter it;
    it_init(&it, root);
    printf("%s ->", "[1,[4,[6]],[],[[]],2]");
    while (it_has_next(&it))
        printf(" %d", it_next(&it));
    printf("\n");
    it_free(&it);
    nl_free(root);
    return 0;
}
