#include <stdio.h>
#include <string.h>

char *my_strcpy(char *dst, const char *src) {
    char *d = dst;
    while ((*d++ = *src++) != '\0')
        ;
    return dst;
}

char *my_strcat(char *dst, const char *src) {
    my_strcpy(dst + strlen(dst), src);
    return dst;
}

int my_strcmp(const char *a, const char *b) {
    const unsigned char *p = (const unsigned char *)a;
    const unsigned char *q = (const unsigned char *)b;
    while (*p != '\0' && *p == *q) {
        p++;
        q++;
    }
    return *p - *q;
}

const char *my_strstr(const char *hay, const char *needle) {
    size_t i;
    for (;; hay++) {
        i = 0;
        while (needle[i] != '\0' && hay[i] == needle[i])
            i++;
        if (needle[i] == '\0')
            return hay;
        if (*hay == '\0')
            return NULL;
    }
}

void reverse(char *s) {
    size_t n = strlen(s);
    size_t i, j;
    char t;
    if (n < 2)
        return;
    for (i = 0, j = n - 1; i < j; i++, j--) {
        t = s[i];
        s[i] = s[j];
        s[j] = t;
    }
}

int main(void) {
    char buf[32];
    const char *hit;
    char w[] = "Hello", e[] = "";

    my_strcpy(buf, "Hello, ");
    my_strcat(buf, "World!");
    printf("copy + cat: \"%s\"\n", buf);

    printf("my_strcmp(\"apple\", \"apricot\") = %d\n",
           my_strcmp("apple", "apricot"));
    printf("my_strcmp(\"\\xe9\", \"e\") = %d\n", my_strcmp("\xe9", "e"));

    hit = my_strstr(buf, "World");
    printf("my_strstr \"World\": index %d\n", (int)(hit - buf));
    printf("my_strstr \"xyz\": %s\n",
           my_strstr(buf, "xyz") == NULL ? "NULL" : "found");

    reverse(w);
    reverse(e);
    printf("reversed: \"%s\", empty stays \"%s\"\n", w, e);
    return 0;
}
