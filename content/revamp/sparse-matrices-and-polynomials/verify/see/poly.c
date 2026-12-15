#include <stdio.h>
#include <stdlib.h>

/* one term coef * x^exp; a polynomial is a list of terms with exponents
   strictly decreasing and no zero coefficients (the empty list is 0) */
struct term { int coef, exp; struct term *next; };

struct term *new_term(int coef, int exp, struct term *next)
{
    struct term *t = malloc(sizeof *t);
    if (t == NULL) { perror("malloc"); exit(EXIT_FAILURE); }
    t->coef = coef; t->exp = exp; t->next = next;
    return t;
}

struct term *poly_add(const struct term *a, const struct term *b)
{
    struct term head, *tail = &head;   /* dummy head */
    int c, e;
    head.next = NULL;
    while (a != NULL || b != NULL) {
        if (b == NULL || (a != NULL && a->exp > b->exp)) {
            c = a->coef; e = a->exp; a = a->next;
        } else if (a == NULL || b->exp > a->exp) {
            c = b->coef; e = b->exp; b = b->next;
        } else {                       /* like terms */
            c = a->coef + b->coef; e = a->exp; a = a->next; b = b->next;
        }
        if (c != 0) {                  /* drop a sum of 0 */
            tail->next = new_term(c, e, NULL);
            tail = tail->next;
        }
    }
    return head.next;
}

/* add c x^e to *p in place: like terms combine, a zero result is unlinked */
void add_term(struct term **p, int c, int e)
{
    struct term *dead;
    while (*p != NULL && (*p)->exp > e)
        p = &(*p)->next;
    if (*p != NULL && (*p)->exp == e) {
        (*p)->coef += c;
        if ((*p)->coef == 0) {
            dead = *p;
            *p = dead->next;
            free(dead);
        }
    } else if (c != 0) {
        *p = new_term(c, e, *p);
    }
}

struct term *poly_mul(const struct term *a, const struct term *b)
{
    struct term *r = NULL;
    const struct term *t;
    for (; a != NULL; a = a->next)
        for (t = b; t != NULL; t = t->next)
            add_term(&r, a->coef * t->coef, a->exp + t->exp);
    return r;
}

/* a = q*b + r with deg r < deg b. Returns 0 if b is 0 or a leading
   coefficient does not divide exactly; the caller frees *q and *r. */
int poly_div(const struct term *a, const struct term *b,
             struct term **q, struct term **r)
{
    const struct term *t;
    int c, e;
    *q = NULL;
    *r = poly_add(a, NULL);            /* a copy of a */
    if (b == NULL) return 0;
    while (*r != NULL && (*r)->exp >= b->exp) {
        if ((*r)->coef % b->coef != 0) return 0;
        c = (*r)->coef / b->coef;
        e = (*r)->exp - b->exp;
        add_term(q, c, e);
        for (t = b; t != NULL; t = t->next)
            add_term(r, -c * t->coef, t->exp + e);   /* r -= c x^e * b */
    }
    return 1;
}

void poly_print(const struct term *p)
{
    const struct term *t;
    int c;
    if (p == NULL) { printf("0"); return; }
    for (t = p; t != NULL; t = t->next) {
        c = t->coef;
        if (t != p) fputs(c < 0 ? " - " : " + ", stdout);
        else if (c < 0) fputs("-", stdout);
        if (c < 0) c = -c;
        if (c != 1 || t->exp == 0) printf("%d", c);
        if (t->exp >= 1) printf("x");
        if (t->exp >= 2) printf("^%d", t->exp);
    }
}

void poly_free(struct term *p)
{
    struct term *next;
    while (p != NULL) {
        next = p->next;
        free(p);
        p = next;
    }
}

/* build a polynomial from n (coefficient, exponent) pairs in any order */
struct term *make(int n, const int ce[][2])
{
    struct term *p = NULL;
    int i;
    for (i = 0; i < n; i++)
        add_term(&p, ce[i][0], ce[i][1]);
    return p;
}

void show(const char *label, const struct term *p)
{
    printf("%s", label);
    poly_print(p);
    printf("\n");
}

static const int P[][2] = {{3, 2}, {2, 1}, {5, 0}};
static const int Q[][2] = {{1, 3}, {-2, 1}, {-5, 0}};
static const int U[][2] = {{1, 1}, {1, 0}};
static const int V[][2] = {{1, 2}, {-1, 1}, {1, 0}};
static const int A[][2] = {{5, 2}, {4, 1}, {2, 0}};
static const int C[][2] = {{1, 2}, {1, 0}};
static const int D[][2] = {{2, 1}};

int main(void)
{
    struct term *p, *q, *s, *u, *v, *w, *a, *c, *d, *quo, *rem;
    p = make(3, P);
    q = make(3, Q);
    s = poly_add(p, q);
    show("P = ", p);
    show("Q = ", q);
    show("P + Q = ", s);

    u = make(2, U);
    v = make(3, V);
    w = poly_mul(u, v);
    show("(x + 1)(x^2 - x + 1) = ", w);

    a = make(3, A);
    if (poly_div(a, u, &quo, &rem)) {
        show("(5x^2 + 4x + 2) / (x + 1): quotient ", quo);
        show("  remainder ", rem);
    }
    poly_free(quo);
    poly_free(rem);

    c = make(2, C);
    d = make(1, D);
    if (!poly_div(c, d, &quo, &rem))
        printf("(x^2 + 1) / (2x): not exact over the integers\n");
    poly_free(quo);
    poly_free(rem);

    poly_free(p); poly_free(q); poly_free(s); poly_free(u); poly_free(v);
    poly_free(w); poly_free(a); poly_free(c); poly_free(d);
    return 0;
}
