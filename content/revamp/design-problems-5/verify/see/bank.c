#include <stdio.h>
#include <stdlib.h>

/* n accounts numbered 1..n; bal[k - 1] is
   the balance of account k. Every operation
   checks first and changes only when every
   check passed. Balances are long. */
typedef struct {
    long *bal;
    int n;
} Bank;

void bank_init(Bank *b, const long bal[],
               int n)
{
    int i;
    b->bal = (long *)malloc(
        (size_t)n * sizeof(long));
    if (b->bal == NULL) exit(1);
    for (i = 0; i < n; i++)
        b->bal[i] = bal[i];
    b->n = n;
}

static int valid(const Bank *b, int acc)
{
    return 1 <= acc && acc <= b->n;
}

/* 1 if done, 0 if an account is missing or
   the money is not there */
int bank_transfer(Bank *b, int from, int to,
                  long money)
{
    if (!valid(b, from) || !valid(b, to))
        return 0;
    if (b->bal[from - 1] < money)
        return 0;
    b->bal[from - 1] -= money;
    b->bal[to - 1] += money;
    return 1;
}

int bank_deposit(Bank *b, int acc,
                 long money)
{
    if (!valid(b, acc))
        return 0;
    b->bal[acc - 1] += money;
    return 1;
}

int bank_withdraw(Bank *b, int acc,
                  long money)
{
    if (!valid(b, acc))
        return 0;
    if (b->bal[acc - 1] < money)
        return 0;
    b->bal[acc - 1] -= money;
    return 1;
}

void bank_free(Bank *b)
{
    free(b->bal);
}

int main(void)
{
    long start[3] = {100, 50, 0};
    Bank b;
    bank_init(&b, start, 3);
    printf("withdraw 3 10 -> %d\n", bank_withdraw(&b, 3, 10));
    printf("transfer 1 2 30 -> %d\n", bank_transfer(&b, 1, 2, 30));
    printf("deposit 4 20 -> %d\n", bank_deposit(&b, 4, 20));
    printf("transfer 2 3 90 -> %d\n", bank_transfer(&b, 2, 3, 90));
    printf("transfer 2 3 80 -> %d\n", bank_transfer(&b, 2, 3, 80));
    printf("withdraw 1 70 -> %d\n", bank_withdraw(&b, 1, 70));
    printf("deposit 2 5 -> %d\n", bank_deposit(&b, 2, 5));
    printf("transfer 3 3 80 -> %d\n", bank_transfer(&b, 3, 3, 80));
    printf("balances: %ld %ld %ld\n", b.bal[0], b.bal[1], b.bal[2]);
    bank_free(&b);
    return 0;
}
