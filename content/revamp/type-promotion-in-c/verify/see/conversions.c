#include <stdio.h>

int main(void) {
    signed char sc = -6;        /* bits 1111 1010 */
    unsigned char uc = 250;     /* the same eight bits */
    int from_sc = sc;           /* sign extension */
    int from_uc = uc;           /* zero extension */
    int big = 300;              /* 0x12C needs nine bits */
    unsigned char low = big;    /* keeps the low eight bits */
    unsigned int wrapped = sc;  /* -6 + 2^32 */
    unsigned int u = 4294967290u;
    int back = u;               /* implementation-defined */

    printf("from_sc = %d, bits 0x%08x\n", from_sc, (unsigned)from_sc);
    printf("from_uc = %d, bits 0x%08x\n", from_uc, (unsigned)from_uc);
    printf("low     = %d, bits 0x%02x\n", low, low);
    printf("wrapped = %u\n", wrapped);
    printf("back    = %d\n", back);
    return 0;
}
