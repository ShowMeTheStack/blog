#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define PREFIX "http://s.ly/"
#define FIRST 1000000u   /* first id: 4 digits */
#define CODE 12          /* room for a code */

/* Every long URL gets the next number; the
   number written in base 62 is the code.
   decode reads the number back and indexes
   the array: no search anywhere. */
static const char DIG[] =
    "0123456789abcdefghijklmnopqrstuvwxyz"
    "ABCDEFGHIJKLMNOPQRSTUVWXYZ";

typedef struct {
    char **url;          /* url[id - FIRST] */
    int n, cap;
} Shortener;

void sh_init(Shortener *s)
{
    s->url = NULL;
    s->n = 0;
    s->cap = 0;
}

/* id in base 62, most significant first */
static void to62(unsigned id, char *out)
{
    char tmp[CODE];
    int k = 0, i;
    do {
        tmp[k++] = DIG[id % 62];
        id /= 62;
    } while (id > 0);
    for (i = 0; i < k; i++)
        out[i] = tmp[k - 1 - i];
    out[k] = '\0';
}

/* the number a base 62 code stands for */
static unsigned from62(const char *code)
{
    unsigned id = 0;
    const char *d;
    while (*code != '\0') {
        d = strchr(DIG, *code++);
        if (d == NULL)
            return 0;    /* not a code */
        id = id * 62 + (unsigned)(d - DIG);
    }
    return id;
}

/* returns the short URL in out[] */
void sh_encode(Shortener *s, const char *url,
               char *out)
{
    if (s->n == s->cap) {
        s->cap = s->cap ? 2 * s->cap : 16;
        s->url = (char **)realloc(s->url,
            (size_t)s->cap * sizeof(char *));
        if (s->url == NULL)
            exit(1);
    }
    s->url[s->n] = (char *)malloc(
        strlen(url) + 1);
    if (s->url[s->n] == NULL)
        exit(1);
    strcpy(s->url[s->n], url);
    strcpy(out, PREFIX);
    to62(FIRST + (unsigned)s->n,
         out + strlen(PREFIX));
    s->n++;
}

/* the long URL behind a short one, or "" */
const char *sh_decode(const Shortener *s,
                      const char *shorturl)
{
    const char *code = strrchr(shorturl, '/');
    unsigned id;
    if (code == NULL)
        return "";
    id = from62(code + 1);
    if (id < FIRST
        || id - FIRST >= (unsigned)s->n)
        return "";
    return s->url[id - FIRST];
}

void sh_free(Shortener *s)
{
    int i;
    for (i = 0; i < s->n; i++)
        free(s->url[i]);
    free(s->url);
}

int main(void)
{
    Shortener s;
    char a[32], b[32], c[32];
    sh_init(&s);
    sh_encode(&s,
        "https://blog.jyotiprakash.org/hashing", a);
    printf("encode blog -> %s\n", a);
    sh_encode(&s,
        "https://strux.jyotiprakash.org/#topic=oa-linear-insert", b);
    printf("encode strux -> %s\n", b);
    sh_encode(&s, "https://see.jyotiprakash.org/", c);
    printf("encode see -> %s\n", c);
    printf("decode %s -> %s\n", b, sh_decode(&s, b));
    printf("decode %s -> %s\n", a, sh_decode(&s, a));
    printf("decode %s -> %s\n", c, sh_decode(&s, c));
    printf("decode http://s.ly/zzzz -> \"%s\"\n",
           sh_decode(&s, "http://s.ly/zzzz"));
    sh_free(&s);
    return 0;
}
