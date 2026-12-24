#include <stdio.h>

/* Length of the longest run of consecutive characters of s that are all different. */
int distinct_run(const char *s)
{
    int count[256] = {0};
    int left = 0, right, best = 0;
    for (right = 0; s[right] != '\0'; right++) {
        count[(unsigned char)s[right]]++;
        while (count[(unsigned char)s[right]] > 1) {
            count[(unsigned char)s[left]]--;
            left++;
        }
        if (right - left + 1 > best)
            best = right - left + 1;
    }
    return best;
}

int main(void)
{
    printf("longest distinct run %d\n", distinct_run("stressed"));
    return 0;
}
