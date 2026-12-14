#ifndef ALLOC_H
#define ALLOC_H

#include <stddef.h>

void pool_init(void);
void *my_malloc(size_t n);
void my_free(void *p);
int check_heap(void);    /* 1 if every invariant holds */
void dump_heap(void);

#endif
