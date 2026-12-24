/* Is the text an IPv4 address (4 decimal parts 0..255,
   dots between, no leading zero), an IPv6 address
   (8 parts of 1 to 4 hex digits, colons between), or
   neither? One pass over the characters, no library:
   a part scanner for each kind and one walker that
   checks the separators and counts the parts.
   ip_kind returns 4, 6 or 0. */
#include <stdio.h>

/* one IPv4 part: its length, or 0 if it is not valid */
static int v4_part(const char *s)
{
    int len = 0, value = 0;

    while (s[len] >= '0' && s[len] <= '9') {
        if (len == 3)
            return 0;              /* a 4th digit */
        value = value * 10 + (s[len] - '0');
        len++;
    }
    if (len == 0 || value > 255)
        return 0;
    if (len > 1 && s[0] == '0')
        return 0;                  /* leading zero */
    return len;
}

/* one IPv6 part: 1 to 4 hex digits, any case */
static int v6_part(const char *s)
{
    int len = 0;

    while ((s[len] >= '0' && s[len] <= '9') ||
           (s[len] >= 'a' && s[len] <= 'f') ||
           (s[len] >= 'A' && s[len] <= 'F'))
        len++;
    return len >= 1 && len <= 4 ? len : 0;
}

/* exactly want parts, sep between them, nothing else */
static int parts_ok(const char *s, char sep, int want,
                    int (*part)(const char *))
{
    int count = 0, i = 0, len;

    for (;;) {
        len = part(s + i);
        if (len == 0)
            return 0;
        i += len;
        count++;
        if (s[i] == '\0')
            return count == want;
        if (s[i] != sep || count == want)
            return 0;
        i++;
    }
}

int ip_kind(const char *s)
{
    if (parts_ok(s, '.', 4, v4_part))
        return 4;
    if (parts_ok(s, ':', 8, v6_part))
        return 6;
    return 0;
}

static const char *name(int kind)
{
    return kind == 4 ? "IPv4" : kind == 6 ? "IPv6" : "Neither";
}

int main(void)
{
    static const char *const t[] = {
        "10.0.37.200", "fe80:0:0:0:02a1:bc3f:0001:9f",
        "10.0.037.200", "10.0.37.256", "fe80::1"
    };
    int i;

    for (i = 0; i < 5; i++)
        printf("%s: %s\n", t[i], name(ip_kind(t[i])));
    return 0;
}
