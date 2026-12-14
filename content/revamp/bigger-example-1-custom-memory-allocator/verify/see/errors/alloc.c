/* alloc.c: a first-fit allocator over a fixed pool (C89 variant) */
#include <stdio.h>
#include <string.h>
#include "alloc.h"

#define POOL_SIZE 1024
#define ALIGN 16

typedef struct Block {
    size_t size;         /* payload bytes, a multiple of ALIGN */
    struct Block *next;  /* next free block, in address order */
} Block;

/* header size, rounded up so that every payload stays aligned */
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

void pool_init(void) {
    free_list = (Block *)pool;
    free_list->size = POOL_SIZE - HDR;
    free_list->next = NULL;
}

void *my_malloc(size_t n) {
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
        if (b->size >= n + HDR + ALIGN) {          /* split */
            rest = (Block *)((unsigned char *)b + HDR + n);
            rest->size = b->size - n - HDR;
            rest->next = b->next;
            b->size = n;
            *link = rest;
        } else {
            *link = b->next;                        /* take it whole */
        }
        b->next = NULL;
        return (unsigned char *)b + HDR;
    }
    return NULL;
}

/* the block whose payload starts at p, or NULL */
static Block *find_block(const void *p) {
    unsigned char *q = pool;
    Block *b;
    while (q < pool + POOL_SIZE) {
        b = (Block *)q;
        if ((void *)(q + HDR) == p)
            return b;
        q = end_of(b);
    }
    return NULL;
}

void my_free(void *p) {
    Block *b;
    Block *prev = NULL;
    Block *cur = free_list;
    if (p == NULL)
        return;
    b = find_block(p);
    if (b == NULL) {
        fprintf(stderr, "my_free: not a block from this pool\n");
        return;
    }
    while (cur != NULL && cur < b) {
        prev = cur;
        cur = cur->next;
    }
    if (cur == b) {
        fprintf(stderr, "my_free: double free\n");
        return;
    }
    b->next = cur;                                  /* insert in order */
    if (prev != NULL) prev->next = b; else free_list = b;
    if (cur != NULL && end_of(b) == (unsigned char *)cur) {
        b->size += HDR + cur->size;                 /* merge with next */
        b->next = cur->next;
    }
    if (prev != NULL && end_of(prev) == (unsigned char *)b) {
        prev->size += HDR + b->size;                /* merge with previous */
        prev->next = b->next;
    }
}

static int fail(const char *why, const unsigned char *q) {
    if (q != NULL)
        fprintf(stderr, "check_heap: %s at offset %lu\n", why,
                (unsigned long)(q - pool));
    else
        fprintf(stderr, "check_heap: %s\n", why);
    return 0;
}

int check_heap(void) {
    const unsigned char *end = pool + POOL_SIZE;
    Block *f = free_list;
    int prev_free = 0;
    unsigned char *q;
    Block *b;
    size_t room;
    int is_free;
    for (q = pool; q < end; ) {
        b = (Block *)q;
        room = (size_t)(end - q);
        if (room < HDR + ALIGN || b->size < ALIGN ||
            b->size % ALIGN != 0 || b->size > room - HDR)
            return fail("bad block size", q);
        is_free = (b == f);
        if (is_free && prev_free)
            return fail("two free blocks side by side", q);
        if (is_free)
            f = f->next;
        prev_free = is_free;
        q += HDR + b->size;
    }
    if (f != NULL)
        return fail("free list out of order or not a block", NULL);
    return 1;
}

void dump_heap(void) {
    Block *f = free_list;
    unsigned char *q;
    Block *b;
    int is_free;
    for (q = pool; q < pool + POOL_SIZE; ) {
        b = (Block *)q;
        is_free = (b == f);
        if (is_free)
            f = f->next;
        printf("[%lu %s %lu] ", (unsigned long)(q - pool),
               is_free ? "free" : "used", (unsigned long)b->size);
        q = end_of(b);
    }
    printf("\n");
}
