/* naive.c: a free that pushes blocks on the head of an unordered list
   and merges only list neighbours (C89 variant). */
#include <stdio.h>
#include <string.h>
#include <stddef.h>

#define POOL_SIZE 1024
#define ALIGN 16

typedef struct Block {
    size_t size;
    struct Block *next;
} Block;

#define HDR ((sizeof(Block) + ALIGN - 1) & ~(size_t)(ALIGN - 1))

/* C89 has no _Alignas: a union with these members is aligned for each of them */
static union {
    unsigned char bytes[POOL_SIZE];
    double d;
    long l;
    void *p;
} pool_u;
#define pool pool_u.bytes
static Block *free_list = NULL;

static size_t round_up(size_t n) {
    return (n + ALIGN - 1) & ~(size_t)(ALIGN - 1);
}

static unsigned char *end_of(Block *b) {
    return (unsigned char *)b + HDR + b->size;
}

static void pool_init(void) {
    free_list = (Block *)pool;
    free_list->size = POOL_SIZE - HDR;
    free_list->next = NULL;
}

static void *my_malloc(size_t n) {
    Block **link;
    Block *b;
    Block *rest;
    if (n == 0 || n > POOL_SIZE)
        return NULL;
    n = round_up(n);
    for (link = &free_list; *link != NULL; link = &(*link)->next) {
        b = *link;
        if (b->size < n)
            continue;
        if (b->size >= n + HDR + ALIGN) {
            rest = (Block *)((unsigned char *)b + HDR + n);
            rest->size = b->size - n - HDR;
            rest->next = b->next;
            b->size = n;
            *link = rest;
        } else {
            *link = b->next;
        }
        b->next = NULL;
        return (unsigned char *)b + HDR;
    }
    return NULL;
}

static void naive_free(void *p) {
    Block *b;
    Block *cur;
    if (p == NULL) return;
    b = (Block *)((unsigned char *)p - HDR);
    b->next = free_list;                  /* push on the head */
    free_list = b;
    for (cur = free_list; cur != NULL && cur->next != NULL; ) {
        if (end_of(cur) == (unsigned char *)cur->next) {
            cur->size += HDR + cur->next->size;   /* merge list neighbours */
            cur->next = cur->next->next;
        } else {
            cur = cur->next;
        }
    }
}

static int on_free_list(Block *b) {
    int steps = 0;
    Block *f;
    for (f = free_list; f != NULL && steps < 100; f = f->next, steps++)
        if (f == b) return 1;
    return 0;
}

static void dump_heap(void) {
    unsigned char *q;
    Block *f;
    int steps = 0;
    for (q = pool; q < pool + POOL_SIZE; q = end_of((Block *)q))
        printf("[%lu %s %lu] ", (unsigned long)(q - pool),
               on_free_list((Block *)q) ? "free" : "used",
               (unsigned long)((Block *)q)->size);
    printf("\n");
    printf("free list order:");
    for (f = free_list; f != NULL && steps < 8; f = f->next, steps++)
        printf(" %lu", (unsigned long)((unsigned char *)f - pool));
    printf("\n");
}

int main(void) {
    char *a;
    double *b;
    int *c;
    void *big;
    pool_init();
    a = my_malloc(10);
    b = my_malloc(5 * sizeof *b);
    c = my_malloc(100);
    naive_free(a);
    naive_free(c);
    naive_free(b);
    printf("free order acb: ");
    dump_heap();
    big = my_malloc(1000);
    printf("my_malloc(1000) %s\n", big ? "succeeded" : "failed");
    return 0;
}
