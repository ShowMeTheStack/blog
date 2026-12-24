#include <stdio.h>
#include <stdlib.h>

/* Memory of n units, 0..n-1. Only the
   allocated blocks are stored, sorted by
   start; the free space is the gaps
   between them. */
typedef struct {
    int start, size, id;
} Block;

typedef struct {
    Block *b;     /* b[0..nb-1], by start */
    int nb, n;
} Alloc;

void alloc_init(Alloc *m, int n)
{
    m->b = (Block *)malloc(
        (size_t)n * sizeof(Block));
    if (m->b == NULL) exit(1);
    m->nb = 0;
    m->n = n;
}

/* first fit: the leftmost gap of at least
   size units gets the block; returns its
   first unit, or -1 when no gap is big enough */
int alloc_get(Alloc *m, int size, int id)
{
    int j, t, end = 0;    /* end of the last block */
    for (j = 0; j <= m->nb; j++) {
        int gap = (j < m->nb ? m->b[j].start
                             : m->n) - end;
        if (gap >= size) {
            for (t = m->nb; t > j; t--)
                m->b[t] = m->b[t - 1];
            m->b[j].start = end;
            m->b[j].size = size;
            m->b[j].id = id;
            m->nb++;
            return end;
        }
        if (j < m->nb)
            end = m->b[j].start + m->b[j].size;
    }
    return -1;
}

/* free every block of id; returns the units */
int alloc_release(Alloc *m, int id)
{
    int j, w = 0, freed = 0;
    for (j = 0; j < m->nb; j++) {
        if (m->b[j].id == id)
            freed += m->b[j].size;
        else
            m->b[w++] = m->b[j];
    }
    m->nb = w;
    return freed;
}

void alloc_free(Alloc *m)
{
    free(m->b);
}

int main(void)
{
    Alloc m;
    alloc_init(&m, 10);
    printf("allocate 3 for 1 -> %d\n", alloc_get(&m, 3, 1));
    printf("allocate 2 for 2 -> %d\n", alloc_get(&m, 2, 2));
    printf("allocate 1 for 3 -> %d\n", alloc_get(&m, 1, 3));
    printf("free 2 -> %d\n", alloc_release(&m, 2));
    printf("allocate 2 for 4 -> %d\n", alloc_get(&m, 2, 4));
    printf("allocate 5 for 5 -> %d\n", alloc_get(&m, 5, 5));
    printf("free 1 -> %d\n", alloc_release(&m, 1));
    printf("allocate 4 for 5 -> %d\n", alloc_get(&m, 4, 5));
    printf("allocate 3 for 4 -> %d\n", alloc_get(&m, 3, 4));
    printf("free 4 -> %d\n", alloc_release(&m, 4));
    printf("free 9 -> %d\n", alloc_release(&m, 9));
    alloc_free(&m);
    return 0;
}
