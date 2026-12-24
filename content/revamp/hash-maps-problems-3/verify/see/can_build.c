#include <stdio.h>

/* 1 if every letter of note can be cut out of mag,
   each letter of mag used at most once. Lower case
   letters only. */
int can_build(const char note[],
              const char mag[])
{
    int cnt[26] = {0}, i;
    for (i = 0; mag[i]; i++)
        cnt[mag[i] - 'a']++;      /* count mag */
    for (i = 0; note[i]; i++) {
        cnt[note[i] - 'a']--;     /* use one copy */
        if (cnt[note[i] - 'a'] < 0)
            return 0;             /* none left */
    }
    return 1;
}

int main(void)
{
    printf("banana from bandanna: %d\n", can_build("banana", "bandanna"));
    printf("banana from bandage: %d\n", can_build("banana", "bandage"));
    return 0;
}
